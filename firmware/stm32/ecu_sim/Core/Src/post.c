/**
 * @file    post.c
 * @brief   POST code 기록과 출력: 부팅 단계마다 1바이트 code를 UART1로 내보낸다.
 *
 * 역할
 *   - PC BIOS가 port 0x80으로 POST code를 내보내듯, 이 프로젝트는 UART1로
 *     2자리 hex code를 출력한다. 마지막으로 찍힌 code가 "어디까지 정상이었나"를 알려 준다.
 *   - 정상 부팅 순서: 01 02 03 10 11 30 31 32 33 AA
 *   - UART 초기화(11) 전에 기록한 code(01 02 03 10)는 보관했다가 UART가 준비되면 출력한다.
 *
 * Code 범위 (상세: docs/post-codes.md)
 *   0x0_  main() 진입, HAL_Init, SystemClock_Config
 *   0x1_  GPIO, USART1 초기화
 *   0x2_  self-test (계획: 트랙 D, Flash CRC, DTC 영역)
 *   0x3_  CAN (30 init, 31 start, 32 filter, 33 RX interrupt)
 *   0xAA  부팅 완료, main loop 진입
 *   0xE_  error = 0xE0 + 실패한 phase (예: CAN 단계 실패 → E3)
 *
 * 사용 흐름
 *   post_phase(0x3);              단계 진입 표시 (출력 없음)
 *   ...초기화...
 *   post_code(POST_CAN_INIT_OK);  성공하면 code 기록 + 출력
 *   실패 → Error_Handler() → post_error() → "E3" 출력 후 멈춤
 *
 * 사용 규칙
 *   - main context에서만 부른다. UART blocking 출력이라 interrupt 안에서는 쓰지 않는다.
 *   - code 값은 post.h의 #define만 쓴다 (숫자 직접 쓰지 않기).
 *   - 새 code를 추가하면 post.h, docs/post-codes.md를 같이 고친다.
 *
 * 왜 이렇게 했나
 *   - ST-LINK가 없어 debugger로 멈춘 위치를 볼 수 없다 → 출력 하나로 멈춘 단계를 구분.
 *   - phase를 따로 기록해, 어떤 init이 실패해도 Error_Handler 하나에서 E_ code를 만든다.
 *   - printf 대신 HEX 표로 직접 변환: 코드가 작고, 초기화 초반에도 동작이 예측 가능.
 *
 * POST vs DTC
 *   - POST : 부팅 중 한 번, "초기화가 어디까지 됐나". 저장하지 않는다.
 *   - DTC : 동작 중 계속, "무슨 고장이 났나". 저장하고 진단기로 읽는다 (step 12~).
 *   - 같은 고장을 두 방식으로 비교: step 23, 트랙 F
 *
 * 관련 문서
 *   - docs/post-codes.md     code 표, 출력 형식
 *   - docs/notes/04-1.md     설계 이유
 */
#include "post.h"
#include "main.h"                          /* HAL, UART_HandleTypeDef */

extern UART_HandleTypeDef huart1;          /* main.c에 있는 USART1 핸들 */

#define POST_EARLY_MAX  8u                 /* UART 켜기 전 코드 보관 개수 */

// static 사용 - 이 파일안에서만 보이게 하고, post_phase s_phase 접근 가능하게 함
// volatile - 나중에 인터럽트나 에러 처리에서도 읽을 수 있어서 컴파일러가 최적화로 없애지 못하게 함 
static volatile uint8_t s_phase = 0x0u;    /* 지금 진행 중인 단계 (앞자리) */
static uint8_t s_early[POST_EARLY_MAX];    /* UART 켜기 전 코드 보관함 */
static uint8_t s_early_count = 0u;
static const char HEX[] = "0123456789ABCDEF";

/* USART1이 초기화되었는가? */
static int uart_ready(void)
{
  return huart1.gState != HAL_UART_STATE_RESET;
}

/* 코드 하나를 "11 " 또는 "AA\r\n" 형식으로 보낸다 */
static void send(uint8_t code)
{
  uint8_t  buf[6];
  uint16_t len = 0;

  buf[len++] = HEX[code >> 4];          /* 윗자리 16진수 글자 (위의 4비트 ex. 0x31에서 3) */
  buf[len++] = HEX[code & 0x0Fu];       /* 아랫자리 16진수 글자 (아래 4비트 ex. 0x31에서 1) */

  if (code == POST_RESET) {                /* 새 부팅은 항상 새 줄에서 시작 */
    buf[len++] = '\r';
    buf[len++] = '\n';
  }

  if (code == POST_BOOT_DONE || (code & 0xF0u) == POST_ERR_BASE) {
    buf[len++] = '\r';
    buf[len++] = '\n';
  } else {
    buf[len++] = ' ';
  }

  // 블로킹 전송 - 시간 제한을 두는 이유는 UART가 고장나도 POST 함수 때문에 보드가 멈추면 안됨
  HAL_UART_Transmit(&huart1, buf, len, 10);
}

void post_code(uint8_t code)
{
  s_phase = (uint8_t)(code >> 4);          /* 통과한 코드의 단계로 맞춰 둔다 */

  if (!uart_ready()) {                     /* 아직 UART가 없으면 보관만 */
    if (s_early_count < POST_EARLY_MAX) {
      s_early[s_early_count++] = code;
    }
    return;
  }

  for (uint8_t i = 0; i < s_early_count; i++) {  /* 보관해 둔 것부터 순서대로 */
    send(s_early[i]);
  }
  s_early_count = 0;

  send(code);
}

void post_phase(uint8_t phase)
{
  s_phase = (uint8_t)(phase & 0x0Fu);
}

void post_error(void)
{
  post_code((uint8_t)(POST_ERR_BASE | s_phase));
}