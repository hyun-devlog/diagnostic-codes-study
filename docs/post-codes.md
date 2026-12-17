# ECU 시뮬레이터 POST 코드표

- 대상: Hiwonder RRC Lite (STM32F407VET6), `firmware/stm32/ecu_sim`
- 출력: USART1 (PA9 TX), Mac 시리얼 터미널
- 규칙: 부팅이 진행될수록 값이 커진다. 마지막으로 보인 코드 = 마지막으로 통과한 단계 

## 출력 형식 

- 코드 하나 = 16진수 2자리 + 공백 (예: `11 `)
- `AA`(부팅 완료)와 `E_`(에러) 뒤에는 줄바꿈 
- USART1 초기화 전 코드(`01 ~ 03`)는 RAM에 보관했다가 USART1이 준비되면 순서대로 먼저 출력
- Terminal: 115200 8N1, DTR/RTS 끔
  ```bash
  ~/.venvs/serial/bin/python -m serial.tools.miniterm /dev/cu.usbserial-5AE20059131 115200 --dtr 0 --rts 0
  ```
- 구현: `Core/Inc/post.h`, `Core/Src/post.c`


## 범위
| 범위 | 단계 | 우리 보드에서 하는 일 | 상태 |
|---|---|---|---|
| 0x00 | 사용 안 함 | | |
| 0x01–0x03 | 코어 | 리셋 직후, HAL, 클럭 | 4-1 |
| 0x04–0x0B | 예약: 리셋 원인 | `RCC_CSR` | 트랙 C (워치독) |
| 0x0C–0x0F | 예약: 코어 | | |
| 0x10–0x1F | 기본 입출력 | GPIO, USART1 (POST 출력 자신) | 4-1 |
| 0x20–0x2F | 자체 검사 | 펌웨어 CRC, DTC 저장 영역 | 트랙 D |
| 0x30–0x3F | CAN | CAN1 설정, 버스 참여 | 4-1 |
| 0x40–0x4F | 예약: 애플리케이션 | 수신 필터, 인터럽트, OBD-II 처리 | 이후 단계 |
| 0xAA | 부팅 완료 | 메인 루프 진입 | 4-1 |
| 0xE0–0xEF | 에러 | 0xE + 실패한 단계의 앞자리 | |
| 0xFF | 사용 안 함 | | |

## 진행 코드
| 코드 | 이름 | 의미 | 상태 |
|---|---|---|---|
| 0x01 | POST_RESET | `main()` 진입 (리셋 직후) | 4-1 |
| 0x02 | POST_HAL_OK | `HAL_Init()` 완료, SysTick 동작 | 4-1 |
| 0x03 | POST_CLOCK_OK | `SystemClock_Config()` 완료, 168 MHz | 4-1 |
| 0x10 | POST_GPIO_OK | `MX_GPIO_Init()` 완료 | 4-1 |
| 0x11 | POST_UART_OK | `MX_USART1_UART_Init()` 완료. 여기부터 실제 출력 가능 | 4-1 |
| 0x20 | POST_SELFTEST_START | 자체 검사 시작 | 계획 (트랙 D) |
| 0x21 | POST_FLASH_CRC_OK | 펌웨어 영역 CRC 일치 | 계획 (트랙 D) |
| 0x22 | POST_DTC_AREA_OK | DTC 저장 영역 형식 확인 | 계획 (트랙 D) |
| 0x30 | POST_CAN_INIT_OK | `MX_CAN1_Init()` 완료 (설정만) | 4-1 |
| 0x31 | POST_CAN_START_OK | `HAL_CAN_Start()` 완료 (버스 참여) | 4-1 |
| 0x32 | POST_CAN_FILTER_OK | `HAL_CAN_ConfigFilter()` 호출 성공 (Bank 0, 16-bit ID List Mode, FIFO0 할당) | `31 E3` → 필터 설정값 및 `CAN_FILTER_ENABLE` 설정 확인 |
| 0x33 | POST_CAN_RX_IRQ_OK | `HAL_CAN_ActivateNotification()` 호출 성공 (FIFO0 Message Pending 인터럽트 활성화) | `32 E3` → Notification 설정 확인 |
| 0xAA | POST_BOOT_DONE | 부팅 완료, `while (1)` 진입 | 4-1 |

## 에러 코드
| 코드 | 이름 | 의미 | 상태 |
|---|---|---|---|
| 0xE0 | POST_ERR_CORE | 코어 단계(0x0_) 실패: HAL, 클럭 (HSE 16 MHz 안 켜짐 등) | 4-1 |
| 0xE1 | POST_ERR_IO | 입출력 단계(0x1_) 실패 | 4-1 |
| 0xE2 | POST_ERR_SELFTEST | 자체 검사(0x2_) 실패 → **CAN을 켜지 않음** | 계획 (트랙 D) |
| 0xE3 | POST_ERR_CAN | CAN 단계(0x3_) 실패 | 4-1 |


## 읽는 법
에러 코드 바로 앞의 진행 코드를 같이 보면 정확한 위치를 알 수 있다.

| 터미널에 보인 순서 | 해석 |
|---|---|
| … 11 E3 | `MX_CAN1_Init()`에서 실패 (설정 값 문제) |
| … 11 30 E3 | `HAL_CAN_Start()`에서 실패 (RX가 버스를 조용하다고 읽지 못함) |
| … 11 30 (E 코드 없이 멈춤) | `30` 다음 어딘가에 **갇힘** (4-1 실험 B) |
| … 11 30 31 AA | 정상 부팅 (트랙 D 전) |
| … 11 20 E2 | 펌웨어 CRC 불일치 (트랙 D 후) |
| … 11 20 21 22 30 31 AA | 정상 부팅 (트랙 D 후) |

### 정상 부팅 순서

| 적용 step | 정상 출력 |
|---|---|
| 04-1 ~ 04-2 | `01 02 03 10 11 30 31 AA` |
| 05 ~ (현재) | `01 02 03 10 11 30 31 32 33 AA` |

## 설계 의도 

### 참고한 설계 규칙: AMI Aptio BIOS

| AMI Aptio의 규칙 | 이 코드표에 반영한 방식 |
|---|---|
| 체크포인트는 보통 I/O 포트 0x80으로 출력하지만, 다른 곳으로 보내도록 설정할 수 있다 | 포트 0x80 대신 USART1으로 출력 |
| 부팅 단계(SEC → PEI → DXE → BDS)마다 범위가 정해져 있다 (예: 0x01–0x0B SEC, 0x90–0xCF BDS) | 단계별로 16진수 앞자리를 나눔 |
| 부팅이 진행될수록 값이 커진다 | 같은 규칙 |
| 단계마다 에러 범위가 따로 있다 (예: 0x0C–0x0F SEC 에러, 0xD0–0xDF DXE 에러) | 에러를 0xE_ 한 구간으로 모음 |
| 0x00은 사용하지 않는다 | 같은 규칙 (0xFF도 비움) |
| 코어 코드표에는 칩셋·보드별 코드가 없고, OEM 구간을 비워 둔다 | 아직 만들지 않은 기능의 구간을 예약 |

### 결정별 근거

| 결정 | 근거 |
|---|---|
| **앞자리 = 단계** | 단계가 적어서 16진수 한 글자로 구분된다. `3x`가 보이면 표를 안 봐도 CAN 쪽이다 |
| **부팅 순서대로 커짐** | 마지막 코드가 0x30이면 0x0_, 0x1_, 0x2_ 단계는 모두 통과했다는 뜻이 된다 |
| **자체 검사(0x2_)를 CAN(0x3_)보다 먼저** | 펌웨어가 깨졌을 수 있는데 검사 전에 CAN 버스에 참여하면, 깨진 펌웨어가 버스에 엉뚱한 프레임을 보낼 수 있다. 차량 안전 표준(ISO 26262)도 안전 관련 시스템을 **쓰기 전에** 정상 상태인지 확인하도록 한다. 그래서 검사가 실패하면(0xE2) CAN을 아예 켜지 않는다 |
| **0x00, 0xFF 안 씀** | 0x00은 초기화 안 된 변수의 기본값, 0xFF는 지워진 플래시 값이자 UART 선이 끊겨 계속 High일 때 읽히는 값이다. 진짜 코드와 헷갈리지 않게 비운다 |
| **0x04–0x0B 예약** | 워치독 단계에서 리셋 원인(`RCC_CSR`)을 넣을 자리. AMI의 SEC 실행(0x01–0x0B)과 SEC 에러(0x0C–0x0F) 경계에 맞췄다 |
| **0x40 예약** | AMI가 OEM 구간을 비워 두듯, 이후 단계(OBD-II 처리)의 자리를 미리 남긴다 |
| **에러 = 0xE + 단계** | 단계가 적어서 한 구간으로 모았다. 뒷자리가 단계 번호와 같아 `E3` = "CAN 단계 에러"로 바로 읽힌다 |
| **에러를 잘게 나누지 않음** | CubeMX 초기화 함수는 실패하면 모두 같은 `Error_Handler()`를 부른다. 에러 코드 하나로 위치를 다 표현하기 어려우니 **마지막 진행 코드 + 에러 코드**를 같이 본다 |
| **0x30과 0x31을 나눔** | `MX_CAN1_Init()`(설정) 실패는 코드 문제, `HAL_CAN_Start()`(버스 참여) 실패는 배선·전원 문제라 원인이 다르다 |
| **0xAA = 부팅 완료** | 2진수 `10101010`이라 로직 분석기에서도 눈에 띈다. 부트 섹터 서명 `0x55AA`처럼 표시용 값으로 자주 쓰인다 |

### POST 코드는 표준이 아니다

같은 0x30이라도 BIOS 회사와 메인보드마다 뜻이 다르다. 이 코드표도 **이 보드, 이 펌웨어에서만** 의미가 있다. 반대로 DTC(P0xxx 등)는 SAE J2012로 표준화되어 있다. 이 차이가 POST vs DTC 비교의 핵심 중 하나다.


## 변경 기록 

| 날짜 | 단계 | 변경 |
|---|---|---|
| 2026-12-13 | 4-1 | 처음 작성 |
| 2026-12-13 | 4-1 | 0x04–0x0B 리셋 원인 예약 (트랙 C), 근거 추가 |
| 2026-12-13 | 4-1 | 자체 검사(0x2_)와 CAN(0x3_) 순서 변경, 자체 검사 코드 계획 추가 (트랙 D) |
| 2026-12-15 | 4-1 | 출력 형식, 에러 단계 계산 방식, 실험 결과를 반영한 읽는 법, 해결한 문제와 한계 정리 |
| 2026-12-17 | 05 | 0x32, 0x33 추가 (CAN filter, RX interrupt) |


## 참고
- [AMI Aptio 4.x Status Codes](https://help.rm.com/_RMVirtual/Media/Downloads/D3332B_BIOS_POST_CODES.pdf)
- [AMI Aptio V POST 코드 (Supermicro)](https://www.supermicro.com/manuals/other/AMI_AptioV_BIOS_POST_Codes_for_SM_Motherboards.pdf)
- [Oracle Server X5-4: AMI 체크포인트 범위](https://docs.oracle.com/cd/E56388_01/html/E56396/gnwjq.html)
- [ASRock 디버그 코드표](https://www.asrock.com/Support/index.asp?cat=Debug)
- [Intel EFI Status Codes Specification](https://www.intel.com/content/dam/www/public/us/en/documents/reference-guides/efi-status-codes-specification-v092.pdf)
- [Arm Zena: Safety Boot (사용 전 정상 상태 확인)](https://arm-zena-css.docs.arm.com/en/latest/design/safety_boot.html)
- [OSDev Wiki: I/O 포트 (0x80)](https://wiki.osdev.org/I/O_Ports)
- [RM0090: STM32F407 참조 매뉴얼 (RCC_CSR, USART, CRC)](https://www.st.com/resource/en/reference_manual/rm0090-stm32f405415-stm32f407417-stm32f427437-and-stm32f429439-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)
- [ST GitHub: stm32f4xx_hal_uart.c (`gState`, 블로킹 전송)](https://github.com/STMicroelectronics/stm32f4xx-hal-driver/blob/master/Src/stm32f4xx_hal_uart.c)