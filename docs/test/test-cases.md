# Test Cases

> 테스트 결과: ✅ Pass / ❌ Fail / — Not Executed  
> 로그 저장 경로: `docs/test/logs/`

## TC-005: CAN 수신 필터 및 RX 인터럽트 검증

| ID | 테스트 목적 | 입력 (Raspberry Pi) | 기대 결과 | 결과 | 수행 날짜 | 로그 |
|---|---|---|---|---|---|---|
| TC-005-01 | Functional ID 수신 검증 | `cansend can0 7DF#0201050000000000` | `RX 7DF [8] 02 01 05 00 00 00 00 00` 출력 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |
| TC-005-02 | Physical ID 수신 검증 | `cansend can0 7E0#0201050000000000` | `RX 7E0 [8] 02 01 05 …` 출력 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |
| TC-005-03 | Test Control ID 수신 검증 | `cansend can0 6F0#0100000000000000` | `RX 6F0 [8] 01 00 …` 출력 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |
| TC-005-04 | 필터에 등록되지 않은 ID 차단 검증 | `cansend can0 123#1122334455667788` | RX 출력 없음, Pi의 `TX errors` 0 유지 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |
| TC-005-05 | Response ID 차단 검증 | `cansend can0 7E8#0341050000000000` | RX 출력 없음 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |
| TC-005-06 | 활성화된 필터가 없는 상태에서 프레임 수신 차단 및 ACK 응답 검증 | Filter 설정을 주석 처리한 빌드에서 `cansend can0 7DF#0201050000000000` 실행 | RX 출력 없음, Pi의 `TX packets` 1 증가 및 `TX errors` 0 유지 | ✅ | 2026-12-17 | 05-uart, 05-rx-filter |