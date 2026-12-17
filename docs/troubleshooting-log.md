# 문제 해결 기록

DTC가 완성되기 전까지는 POST 코드로 문제를 찾는다.
DTC와 로그·지표가 완성되면 같은 문제를 다시 만들어서 마지막 두 열을 채운다 (트랙 F).

## 기록
| # | 날짜 | 단계 | 증상 | POST 출력 (마지막 코드) | 원인 | 해결 | DTC로는? (나중에) | 지표로는? (나중에) |
|---|---|---|---|---|---|---|---|---|
| 1 | 2026-12-14 | 4-1 ⑤ | `screen`을 연 채 RST하면 CAN·UART 모두 조용 | 없음 (우리 펌웨어가 실행되지 않음) | `screen`이 포트를 열 때 켠 DTR/RTS가 BOOT0/RESET 쪽에 영향을 줘서 부트로더로 들어간 것으로 추정 (회로도 미확인) | DTR/RTS를 끈 miniterm 사용 (`--dtr 0 --rts 0`) | 잡을 수 없음: 펌웨어가 실행되지 않으면 DTC도 없다 | |
| 2 | 2026-12-15 | 4-1 ⑥ (실험 S1) | SN65 3.3V 없이 부팅. CAN 버스에 아무것도 없음. 3.3V 연결 시 `01 02 03`이 0.2 ms 간격으로 몰려 나오고 `04`~`0B`는 빠짐 | `01 02 03 10 11 30 31 AA` (정상처럼 보임) | 트랜시버 전원 없음. `HAL_CAN_Start()`는 성공, 프레임은 mailbox 3개에 쌓여 재전송, 대기칸이 차서 이후 프레임은 건너뜀 (추정) | 3.3V 다시 연결 | | |
| 3 | 2026-12-15 | 4-1 ⑥ (실험 S5) | 일부러 `MX_CAN1_Init()` 뒤에 무한 루프 | `01 02 03 10 11 30` (E 코드 없음) | 실험용 `while (1) { }` | 줄 삭제 | | |
| 4 | 2026-12-15 | 4-1 ⑥ | miniterm을 열기만 해도 보드가 리셋됨 | 열 때마다 `01 … AA` 한 줄 | 포트를 열 때 OS가 DTR/RTS를 잠깐 켰다가 miniterm이 끔 → 그 펄스가 RESET에 전달된 것으로 추정 | 문제 아님. 특성으로 기록 | 해당 없음 | |
| 5 | 2026-12-15 | 4-1 ⑥ | CubeProgrammer `Activating device: KO` | 해당 없음 (부트로더 단계) | miniterm이 포트를 잡고 있었거나, 포트를 만지는 동안 부트로더가 엉뚱한 첫 바이트를 받음 | miniterm 끄기 → BOOT+RST 직후 Connect (Parity Even) | 해당 없음 | |
| 6 | 2026-12-15 | 4-1 ⑥ | 새 코드가 적용되지 않은 것처럼 보임 | `01 02 03 10 11 30 01 02 03 10 11 30` | 실제로는 적용됨. 멈춘 경우 줄바꿈이 없어 두 번의 부팅이 한 줄에 붙어 보임 | `01` 앞 줄바꿈으로 개선 가능 (미적용) | 해당 없음 | |
| 7 | 2026-12-16 | 4-2 ⑤-2 | SH-C30A를 다시 꽂은 뒤 `candump`에 아무것도 안 보임 | 해당 없음 (STM32는 정상 송신) | 뽑기 전에 켠 `candump`가 사라진 옛 장치(3번)에 붙어 있었음. 새 장치는 5번 | `candump` 다시 실행 | 해당 없음 | `ip -s link`의 RX 카운터가 50으로 늘어 있어 **수신은 정상**임을 바로 확인 |
| 8 | `script … python3 -m serial.tools.miniterm` 실행 시 `No module named 'serial'` 오류 발생 | 터미널과 `script` 실행 환경에서 참조하는 Python 인터프리터가 상이함(Anaconda, Homebrew 3.14). 두 환경 모두 `pyserial`이 설치되어 있지 않음 | 전용 가상 환경(`~/venvs/serial`)을 구성하여 `pyserial` 설치. `~/venvs/serial/bin/python -m serial.tools.miniterm`과 같이 인터프리터 경로를 명시하여 실행 |
| 9 | STM32CubeProgrammer 연결 시 `Timeout error … acknowledgement`, `Activating device: KO` 오류 발생 | STM32가 Bootloader 모드로 진입하지 않은 상태에서 연결을 시도함. 최초 연결 실패 이후 Reset 없이 재연결 시도 | BOOT 버튼을 누른 상태에서 RST 버튼을 누른 후 BOOT 버튼 해제. 1~2초 이내에 Connect 수행. 연결 실패 시 Reset 절차부터 재수행 |
| 10 | Raspberry Pi 5 전원 버튼을 누르면 LED가 녹색에서 적색(Standby)으로 즉시 전환되며 부팅 실패 | 공급 전압 부족으로 추정. 부팅 실패 시점의 상태가 `get_throttled`에 기록되지 않아 정확한 원인은 확인하지 못함 | (실제 수행한 조치 기재) 이후 정상 부팅 확인. `vcgencmd get_throttled` = `0x0`, `pmic_read_adc EXT5V_V` = 5.018 V 확인. 동일 문제 재발 시 27 W(5 V, 5 A) 전원 어댑터로 교체 예정 |

## 도구 관련 (POST와 무관)
| # | 날짜 | 증상 | 원인 | 해결 |
|---|---|---|---|---|
| T1 | 2026-12-14 | `screen`이 안 꺼지고 `pkill screen`으로도 안 죽음 | 세션이 Detached, 본체 프로세스 이름이 대문자 `SCREEN` | `screen -S 번호 -X quit`, `pkill -i screen` |
| T2 | 2026-12-14 | `screen`에서 `control + A`가 안 먹음 | 터미널 쪽에서 키가 전달되지 않음 | 다른 탭에서 세션 종료 |
| T3 | 2026-12-15 | `pip install` → `externally-managed-environment` | Homebrew Python의 PEP 668 보호 | `~/.venvs/serial` 가상 환경 |
| T4 | 2026-12-14 | `ip link … up type can bitrate 500000` → `Device or resource busy` | can0가 이미 UP 상태 | `down` 후 다시 설정하거나 그대로 사용 |
| T5 | 2026-12-16 | `arm-none-eabi-nm: command not found` | 툴체인이 VS Code 확장 번들 안에 있고 PATH에 없음 (경로에 공백) | `~/.zshrc`에 따옴표로 감싼 경로를 PATH에 추가 |
| T6 | 2026-12-16 | `nm`, `objdump`만 치면 엉뚱한 결과 | 접두사 없는 것은 Mac용 LLVM 도구 | `arm-none-eabi-` 접두사 도구 사용 |
| T7 | `vcgencmd get_throttled`, `vcgencmd pmic_read_adc EXT5V_V` | Raspberry Pi 5의 전원 상태 확인 (저전압 발생 이력 및 5 V 공급 전압 측정) |
| T8 | `arm-none-eabi-objdump -s -j .isr_vector`, `arm-none-eabi-nm` | Vector Table의 특정 IRQ 항목에 등록된 인터럽트 핸들러 확인 |

T7 확인
![raspberrypi_voltage](img/raspberrypi_voltage.png)

## 지금까지의 관찰
| POST가 잡은 것 | POST가 못 잡은 것 |
|---|---|
| 초기화 순서 안에서 멈춘 위치 (3번) | 펌웨어가 실행되지 않음 (1번) |
| | 부팅 후 통신이 실제로 안 됨 (2번) |

## 작성 규칙
- POST 출력은 터미널에 보인 **마지막 몇 개 코드를 그대로** 적는다 (예: `11 30 E3`)
- POST로 **못 찾은** 문제도 적는다. POST의 한계를 보여 주는 기록이다
- 실험으로 일부러 만든 고장은 단계 칸에 `(실험 S번호)`를 붙인다
- "DTC로는?", "지표로는?" 열: 같은 문제가 그 방식으로 잡히는지, 어떤 코드·값인지, 잡히지 않는다면 왜인지
- POST와 무관한 도구 문제는 "도구 관련" 표에 따로 적는다

## 관찰 사항

- (05) `ip -statistics`의 `RX dropped`는 `can0`의 프레임을 수신하는 소켓(`candump` 등)이 없는 상태에서 프레임이 수신될 때 증가하였다.
- (05) `candump` 재실행 시 `tee`는 기존 로그 파일을 덮어쓰므로, 기존 로그를 유지하면서 추가 기록하려면 `tee -a`를 사용해야 한다.
- (05) CAN 프레임의 정상적인 송신 완료에는 수신 노드의 ACK 응답이 필요하다. 따라서 `TX packets`가 증가하고 `TX errors`가 0으로 유지된 결과를 근거로 수신 노드의 ACK 응답이 정상적으로 이루어진 것으로 판단하였다.