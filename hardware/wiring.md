# 배선 (Wiring)

STM32 보드 (ECU 역할)와 Raspberry Pi (진단기 역할)를 CAN 버스로 연결한 구성입니다.

## 부품

| 역할 | 부품 | 메모 |
|---|---|---|
| ECU | Hiwonder RRC Lite (STM32F407VET6) | CAN 컨트롤러 내장, CAN 단자는 없음 |
| 트랜시버 | Waveshare SN65HVD230 CAN Board | 3.3V 전용, 120Ω 종단 저항 내장 |
| USB-CAN 어댑터 | DSD TECH SH-C30A | candleLight 펌웨어 → Linux `gs_usb` |
| 진단기 | Raspberry Pi 5 | Raspberry Pi OS |
| 기타 | 브레드보드, 점퍼선, 1kΩ 저항 2개 | |

## 전체 배선

![전체 배선도](images/wiring-overview.png)

| 시작 | 끝 | 비고 |
|---|---|---|
| RRC Lite PA12 (S4 신호 핀) | 1kΩ → SN65 CAN TX | CAN1_TX |
| RRC Lite PA11 (S3 신호 핀) | 1kΩ → SN65 CAN RX | CAN1_RX |
| RRC Lite I2C 포트 GND | 브레드보드 GND 줄 | |
| Raspberry Pi 1번 핀 (3.3V) | SN65 3.3V | 암–암 점퍼선 |
| Raspberry Pi 6번 핀 (GND) | 브레드보드 GND 줄 | |
| SN65 GND | 브레드보드 GND 줄 | |
| SN65 CANH / CANL | SH-C30A CANH / CANL | 두 선을 꼬아 두면 노이즈에 강함 |
| SH-C30A GND | 브레드보드 GND 줄 | |
| SH-C30A USB | Raspberry Pi USB | |
| RRC Lite UART1 (USB-C) | PC | 펌웨어 업로드, 시리얼 로그 |

- MCU의 CAN 컨트롤러는 TX/RX 디지털 신호만 내고, 트랜시버가 이를 CANH/CANL 차동 신호로 바꾼다.
- **TX → TX, RX → RX**로 연결한다. UART처럼 엇갈리게 연결하지 않는다.

## 브레드보드 배치

![브레드보드 배치도](images/breadboard.png)

| 줄 | 왼쪽 (a~e) | 저항 | 오른쪽 (f~j) |
|---|---|---|---|
| 5 | a5: PA12 | e5 ─ 1kΩ ─ f5 | j5: CAN TX |
| 10 | a10: PA11 | e10 ─ 1kΩ ─ f10 | j10: CAN RX |
| 15 | a15~d15: GND 4개 | | |

## 실제 연결 

![실제 연결](images/real_connecting.png)

## 설계 메모 

### CAN 핀 선택: PA11 / PA12
- STM32F407의 CAN1 후보: PA11/PA12, PB8/PB9, PD0/PD1 (AF9)
- RRC Lite에서 밖으로 나와 있는 건 PWM 서보 포트(S3, S4)의 PA11/PA12뿐이다.
- 이 보드의 USB-C는 USB-시리얼 변환 칩을 거친 UART라서 PA11/PA12를 USB로 쓰지 않는다.
- 근거: [STM32F407 데이터시트 (DS8626)](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf) Table 9

### 신호 핀 판단과 1kΩ 직렬 저항
- 서보 포트는 한 줄에 신호, +, − 세 핀이 있다. 멀티미터 없이, MCU 핀 이름이 인쇄된 **가장 왼쪽 핀**을 신호 핀으로 판단했다.
- 판단이 틀려 + 핀(5V)에 연결될 경우를 대비해 신호선마다 **1kΩ 직렬 저항**을 넣었다.
- ⚠️ **아직 측정으로 확인하지 않음.** 4단계에서 STM32 프레임이 `candump`에 정상적으로 보이는지로 검증한다.

### GND와 3.3V
- 서보 포트의 − 핀 대신, 이름이 인쇄된 **I2C 포트(`5V GND SDA SCL`)의 GND**를 사용한다. 바로 옆이 5V이므로 주의.
- RRC Lite의 3.3V는 SWD 패드(납땜 필요)에만 있어서, SN65의 3.3V는 **Raspberry Pi 1번 핀**에서 가져온다.

### 종단 저항
- SN65HVD230 보드: `121` 칩 저항 = 120Ω (점퍼는 꽂힌 그대로 둠)
- SH-C30A: R120 스위치 ON
- → 버스 양 끝에 120Ω이 하나씩 있으므로 추가 저항 불필요

## 전원 넣기 전 체크리스트

- [ ] SN65 3.3V가 Raspberry Pi **1번 핀**에 연결 (2번·4번은 5V)
- [ ] 서보 포트의 **+ 핀**은 비어 있음
- [ ] PA12 → CAN TX, PA11 → CAN RX
- [ ] GND 4개가 모두 브레드보드 15번 줄
- [ ] CANH와 CANL의 금속 부분이 닿지 않음
- [ ] SH-C30A: Boot OFF, R120 ON

## 주의

- RRC Lite의 원래 펌웨어는 PA11/PA12를 서보 PWM으로 쓸 수 있다. **우리 펌웨어를 올리기 전에는** RRC Lite에 전원을 넣은 채로 CAN 버스에 연결하지 않는다.
- 배선을 바꿀 때는 모든 USB와 전원을 뽑는다.

## 참고 자료

- [Hiwonder RRC Lite](https://www.hiwonder.com/products/rrc-lite)
- [STM32F407 데이터시트 (DS8626)](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf)
- [TI SN65HVD230 데이터시트](https://www.ti.com/lit/pdf/SLOS346)
- [Waveshare Wiki: SN65HVD230 CAN Board](https://www.waveshare.com/wiki/SN65HVD230_CAN_Board)
- [AGL: USB CAN Adaptor (SH-C30A)](https://docs.automotivelinux.org/en/unagi/04_Developer_Guides/20_Tools_Guide/01_CAN/01_USB_CAN_Adaptor/)
- [Raspberry Pi GPIO 핀 배치](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#gpio)
- [SparkFun: How to Use a Breadboard](https://learn.sparkfun.com/tutorials/how-to-use-a-breadboard/all)