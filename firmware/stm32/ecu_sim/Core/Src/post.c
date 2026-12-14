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