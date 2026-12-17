# Diagnostic Code

PC의 **POST Code**와 자동차의 **DTC(Diagnostic Trouble Code)** 를 비교합니다. 
STM32F407로 진단 코드를 내보내는 장치를 직접 만들고, Raspberry Pi 5로 읽어 보면서 두 진단 방식의 차이를 정리합니다.

## 왜 비교하나요?

**공통점**: 둘 다 장치가 스스로 고장을 진단하고, 그 결과를 **코드**로 알려줍니다.

**차이점**: 진단하는 *시점*과 *방식*이 다릅니다.
- **POST Code**: 전원을 켠 직후 한 번 점검하면서 진행 단계와 오류를 코드로 내보냅니다. 코드의 의미는 BIOS 제조사마다 다릅니다.
- **DTC**: 차량이 운행하는 동안 계속 감시하다가 고장을 기록해 두고, 진단기가 요청하면 알려줍니다. 코드 형식은 SAE J2012로 표준화되어 있습니다.

> 같은 "자가 진단 코드"인데, 왜 이렇게 다르게 설계되었을까?에 대해 알아보고자 합니다.

---

## 한눈에 보는 비교표

| 기준 | POST Code | DTC |
|---|---|---|
| 진단 시점 | 전원 인가 직후 및 시스템 부팅 과정 | ECU 동작 중 진단 조건 충족 시 |
| Code 형식 | 일반적으로 1 바이트 16진수 (예: `0x55`) | 영문자 1개 + 16진수 문자 4개 (예: `P0301`) |
| 표준 규격 | 제조사별 정의 (BIOS·메인보드에 따라 상이) | SAE J2012 / ISO 15031-6 |
| 출력 및 조회 경로 | I/O Port `0x80`, POST 카드, Q-Code LED 등 | OBD-II 진단 커넥터(SAE J1962)를 통한 진단기 조회 |
| 통신 방식 | BIOS/UEFI가 초기화 진행 상태를 출력 | 진단기의 요청에 따라 ECU가 응답 (예: OBD-II Service `0x03`) |
| 저장 및 유지 여부 | 실험을 통해 확인 예정 (Lesson 05·07) | 실험을 통해 확인 예정 (Lesson 05·07) |

> 자세한 비교와 실험 근거는 [docs/03-comparison/](docs/03-comparison/)에 정리합니다.

---

## 실습 환경 

| 역할 | 구성 요소 | 주요 사양 및 비고 |
|---|---|---|
| ECU (DTC) / 부팅 장치 (POST) | STM32F407 | bxCAN 컨트롤러 내장 |
| CAN 트랜시버 | SN65HVD230 CAN Board | 3.3 V 동작, CAN 신호 변환 |
| USB-CAN 어댑터 | DSD TECH SH-C30A | candleLight 펌웨어 기반, Linux SocketCAN 인터페이스(`can0`) 사용 |
| 진단기 (Diagnostic Tester) | Raspberry Pi 5 | C++17 + Linux Socket CAN, CMake, GoogleTest / can-utils 기반 진단 환경 |
| 기타 부품 | 브레드보드, 점퍼선, 저항 | CAN 버스 양단에 120 Ω 종단 저항 적용 |

---

## 진행 상황 

### Part 1. 실습 환경 구성 
- [x] 01. 하드웨어 배선 및 CAN 핀 매핑 확인
- [x] 02. Raspberry Pi 5의 Socket CAN 인터페이스(`can0`) 활성화 및 단일 노드 환경에서의 ACK 오류 확인

### Part 2. STM32 CAN 통신 기초 
- [x] 03. CubeMX 기반 CAN1 설정 및 비트 타이밍 계산 (500 kbps)
- [x] 04. CAN 프레임 송신 구현 및 검증 
- [x] 05. CAN 수신 필터 설정 및 프레임 수신 검증

### Part 3. DTC 인코딩 및 디코딩 (C++) 
- [ ] 06. CMake 프로젝트 구성 및 `decodeDtc()` 구현 
- [ ] 07. `encodeDtc()`, `decodeDtcList()` 구현 및 GoogleTest 기반 단위 테스트 

### Part 4. ECU 진단 응답 구현 (STM32) 
- [ ] 08. ISO-TP Single Frame 송신 함수 구현 
- [ ] 09. 진단 요청 수신 및 처리 로직 구현 (`ECU_Poll` → `handle_request`) 
- [ ] 10. Service `0x01`: 냉각수 온도(PID `0x05`) 및 엔진 회전수(PID `0x0C`) 조회
- [ ] 11. Service `0x01`: 지원 PID(PID `0x00`) 및 모니터링 상태(PID `0x01`) 조회

### Part 5. DTC 생명주기 관리 (STM32)
- [ ] 12. DTC 저장 및 상태 관리를 위한 자료구조 설계 
- [ ] 13. 이상 상태 모니터링, DTC 상태 전이(Pending → Confirmed) 및 MTL 제어 구현
- [ ] 14. Service `0x03` / `0x07`: Confirmed DTC 및 Pending DTC 조회 구현
- [ ] 15. Service `0x04`: 진단 정보 초기화 구현 

### Part 6. 진단기 구현 (C++, SocketCAN)
- [ ] 16. CAN RAW 소켓 생성, 커널 수신 필터 설정 및 가상 CAN 인터페이스(`vcan0`) 기반 검증 
- [ ] 17. `poll()` 기반 타임아웃 처리 및 Single Frame 요청·응답 구현 
- [ ] 18. 진단 기능별 CLI 구현 (`scanner status`, `scanner live`, `scanner dtc`)

### Part 7. ISO-TP 멀티 프레임 통신 
- [ ] 19. ECU: First Frame 및 Consecutive Frame 송신, Flow Control 수신 처리
- [ ] 20. 진단기: Flow Control 송신 및 분할 메시지 재조립 
- [ ] 21. Linux 커널의 `CAN_ISOTP` 소켓 기반 재구현 및 직접 구현 방식과 비교

### Part 8. 확장 및 종합 검증 
- [ ] 22. (Optional) Service `0x02`: Freeze Frame 조회 구현 
- [ ] 23. Flash 메모리 기반 DTC 비휘발성 저장 구현 및 POST Code와의 비교 분석

### 나중에 추가

- [ ] 워치독(IWDG) + 리셋 원인(RCC_CSR) — DTC 플래시 저장 이후
- [ ] UDS (0x10, 0x3E, 0x19, 0x14, 0x22, 0x27) — 23단계 이후
- [ ] 같은 고장, 두 가지 진단 (S1~S5, POST vs DTC) — 후반 비교 단계와 함께

---

## 디렉터리 구조 

```text
diagnostic-codes-study/
├── README.md              # 프로젝트 개요 및 진행 상황
├── references.md          # 참고 표준 및 기술 자료
├── hardware/
│   └── wiring.md          # 하드웨어 배선 구성 및 핀 매핑
├── firmware/stm32/
│   ├── ecu_sim/           # OBD-II 기반 ECU 진단 시뮬레이터 (C, STM32 HAL)
│   └── post_sim/          # POST 기반 부팅 자체 점검 시뮬레이터 (구현 예정)
├── scanner/               # Raspberry Pi 기반 진단기 (C++17, SocketCAN)
│   ├── CMakeLists.txt     # 빌드 구성
│   ├── include/           # 헤더 파일
│   ├── src/               # 진단기 소스 코드
│   └── tests/             # GoogleTest 기반 단위 테스트
└── docs/
    ├── 01-post/           # POST 동작 원리 및 코드 체계
    ├── 02-dtc/            # DTC 코드 체계 및 진단 메커니즘
    ├── 03-comparison/     # POST와 DTC의 비교 분석 및 실험 결과
    └── notes/             # 단계별 학습 및 실습 기록
```

---

## 참고 링크

전체 목록은 [references.md](references.md)에 있습니다. 주요 참고 자료는 다음과 같습니다.

- [Power-on self-test](https://en.wikipedia.org/wiki/Power-on_self-test)
- [SAE J2012_202509 Diagnostic Trouble Code Definitions](https://saemobilus.sae.org/standards/j2012_202509-diagnostic-trouble-code-definitions)
- [SAE J2012_201303 (ISO 15031-6) 동등성 설명](https://saemobilus.sae.org/standards/j2012_201303-diagnostic-trouble-code-definitions)
- [OBD-II PIDs](https://en.wikipedia.org/wiki/OBD-II_PIDs)
- [POST Card](https://en.wikipedia.org/wiki/POST_card)
- [Socket CAN](https://docs.kernel.org/networking/can.html)
