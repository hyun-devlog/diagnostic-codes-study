# Architecture

> 기준: Step 05 (CAN 수신 Filter + RX Interrupt)  
> 각 Step이 완료될 때마다 갱신한다. `(Step NN~)`은 아직 구현되지 않은 모듈을 의미한다.

## 1. 시스템 구성

```text
┌──────────────────────────┐         CAN 500 kbit/s          ┌──────────────────────────┐
│ Raspberry Pi 5 (Tester)  │      (120 Ω termination)        │ RRC Lite (ECU)           │
│                          │                                 │ STM32F407VET6, HSE 16 MHz│
│ scanner/  C++ (Step 16~) │  can0 ── SN65HVD230 ═══ CAN ═══ │ bxCAN1 ── Transceiver    │
│ verify/   Python         │          (SH-C30A USB-CAN)      │                          │
│  - python-can, pytest    │                                 │ USART1 115200 ─── USB ───┼──→ Mac/Pi
│  - analysis/ (Log 분석)   │                                 │ (POST Code, Debug 출력)   │   miniterm
└──────────────────────────┘                                 └──────────────────────────┘
```

| 구분 | 역할 | 언어 |
|---|---|---|
| ECU (`STM32`) | 진단 Request 수신 및 Response 처리, DTC 관리, POST 출력 | C |
| Tester (`scanner/`) | 진단기 CLI (`scanner status/live/dtc`) | C++ (Step 16~) |
| Tester (`verify/`) | 자동 검증(TC 실행) 및 로그 분석 | Python |

## 2. ECU 소프트웨어 계층

```text
┌──────────────────────────────────────────────────────────────┐
│ Application                                                  │
│   main.c        초기화 순서 및 Main Loop                        │
│   post.c        POST Code 기록 및 출력                          │
│   (Step 12~)    dtc.c       DTC 저장, 상태, Pending→Confirmed  │
│   (Step 13~)    monitor.c   고장 감지, MIL                     │
├──────────────────────────────────────────────────────────────┤
│ Diagnostic                                                   │
│   (Step 09~)    obd.c       Service 01/03/04/07 처리          │
│   (Step U1~)    uds.c       0x10/0x3E/0x22/0x19/0x14/0x11    │
├──────────────────────────────────────────────────────────────┤
│ Transport                                                    │
│   (Step 08~)    isotp.c     SF (Step 08), FF/CF/FC (Step 19) │
├──────────────────────────────────────────────────────────────┤
│ CAN Interface                                                │
│   can_rx.c      Filter 설정, RX Callback, Mailbox             │
│                 (Step 09~ Ring Buffer)                       │
├──────────────────────────────────────────────────────────────┤
│ HAL / CubeMX 생성 코드                                         │
│   stm32f4xx_hal_can.c, stm32f4xx_it.c, hal_msp.c, usart.c    │
├──────────────────────────────────────────────────────────────┤
│ Hardware: bxCAN1, USART1, NVIC, SysTick                      │
└──────────────────────────────────────────────────────────────┘
```

### 계층 간 호출 규칙

- 각 계층은 바로 아래 계층의 인터페이스를 통해 기능을 호출한다.
- 예를 들어 `obd.c`는 HAL CAN 함수를 직접 호출하지 않고 `isotp.c`를 통해 통신한다.
- `post.c`는 특정 계층에 종속되지 않으며, 초기화 단계에서 POST Code를 기록하는 용도로 사용한다.

## 3. AUTOSAR 매핑

| 이 프로젝트 | AUTOSAR Classic | 역할 | 상태 |
|---|---|---|---|
| HAL CAN + `CAN1_RX0_IRQHandler` | Can (MCAL Driver) | CAN 하드웨어 제어 및 Interrupt 처리 | 완료 |
| `can_rx.c` | CanIf | Frame 전달 및 수신 알림 (`CanIf_RxIndication`) | 완료 Step 05 |
| `isotp.c` | CanTp | ISO 15765-2 분할 및 조립, Flow Control | Step 08, 19 |
| `obd.c`, `uds.c` | Dcm | 진단 Service 처리, NRC, Session 관리 | Step 09~, U1~ |
| `dtc.c`, `monitor.c` | Dem | DTC 저장, Status Byte, Debounce, Freeze Frame | Step 12~ |
| `post.c` | 해당 없음 | 부팅 단계 표시. AUTOSAR에서는 EcuM의 시작 단계 및 Det/Dlt 로그가 유사한 역할 | 완료 Step 04-1 |

## 4. 실행 Context와 데이터 흐름

```text
[Interrupt Context]                         [Main Context]

CAN Frame
 → Filter (Bank 0, IDLIST 16-bit)
 → FIFO0 (3 Slots)
 → CAN1_RX0_IRQHandler
 → HAL_CAN_IRQHandler
 → HAL_CAN_RxFifo0MsgPendingCallback
     GetRxMessage → 복사 → s_rx_ready = 1
                    │
                    └──── One-slot Mailbox ────→ while (1)
                          (Step 09~ Ring Buffer)    can_rx_print_pending()
                                                     복사 → s_rx_ready = 0
                                                     UART 출력
                                                   (Step 09~) ECU_Poll()
                                                     → isotp → obd/uds → Response
```

### Context별 처리 규칙

| 규칙 | 이유 |
|---|---|
| Interrupt Context에서는 Frame 추출, 복사, Flag 설정만 수행 | UART Blocking(약 3 ms)으로 인한 FIFO Overrun 방지 |
| Interrupt 내부에서 `HAL_Delay()` 및 Timeout이 있는 HAL 함수 사용 금지 | CAN1 RX0(5)가 SysTick(15)보다 우선순위가 높아 Tick이 멈출 수 있음 |
| 공유 변수는 각 모듈 내부의 `static volatile` 변수로 제한 | 변수 접근 범위를 제한하고 Main/Interrupt Context 간 공유 상태 관리 |
| 별도의 Interrupt Lock 없이 처리 순서로 동기화 | Callback은 복사 후 Flag 설정, Main Loop는 복사 후 Flag 해제 |

## 5. Interrupt Priority

| IRQ | Preemption Priority | 비고 |
|---|---:|---|
| CAN1 RX0 | 5 | Step 05 |
| SysTick | 15 | CubeMX 기본값, 가장 낮은 우선순위 |
| (Step 19~) CAN1 TX | 미정 | 필요 시 결정 |

- Priority Group: 4 bits Preemption, 0 bits Subpriority
- 숫자가 작을수록 우선순위가 높다.

## 6. CAN ID

| ID | 방향 | 용도 | Filter | 시작 Step |
|---|---|---|---|---|
| `0x7DF` | Tester → ECU | OBD Functional Request (Broadcast) | O | 05 |
| `0x7E0` | Tester → ECU | OBD/UDS Physical Request, ISO-TP Flow Control | O | 05 |
| `0x7E8` | ECU → Tester | Diagnostic Response | 송신 전용 | 08 |
| `0x6F0` | Tester → ECU | Test Control / Fault Injection | O | 13 |
| ~~`0x321`~~ | ECU → Tester | 송신 테스트용 (Step 04에서 사용, Step 05에서 제거) | — | — |

## 7. 부팅 순서와 POST

```text
01 main()
 → 02 HAL_Init()
 → 03 SystemClock_Config()

 → [Phase 1]
    10 GPIO
    11 USART1

 → [Phase 3]
    30 CAN Init
    31 CAN Start
    32 Filter
    33 RX Interrupt

 → AA Main Loop

실패 시:
Error_Handler()
 → post_error()
 → E0 + Phase (예: E3)
```

상세 내용은 `docs/post-codes.md`를 참조한다.

## 8. 디렉터리 구조

| 경로 | 내용 |
|---|---|
| `Core/Src`, `Core/Inc` | ECU 소스 코드 (CubeMX 생성 코드 및 직접 작성 코드) |
| `scanner/` | Tester C++ 구현 (Step 06~), systemd `can0-setup.service` |
| `verify/` | Python 기반 검증 (Step 10~), `analysis/` 로그 분석 |
| `docs/notes/` | 단계별 학습 및 구현 노트 |
| `docs/spec/diag-spec.md` | 진단 사양서 (Step 10~) |
| `docs/test/` | Test Case 및 테스트 로그 (`logs/`) |
| `docs/post-codes.md` | POST Code 정의 및 관리 |
| `docs/troubleshooting-log.md` | 문제 및 해결 과정 기록 |

## 변경 기록

| 날짜 | Step | 변경 사항 |
|---|---|---|
| 2026-12-17 | 05 | 최초 작성. `can_rx.c` (CanIf 역할), CAN1 RX0 Interrupt 추가 및 `0x321` 주기 송신 제거 |
