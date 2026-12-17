/**
 * @file    can_rx.c
 * @brief   CAN1 수신: filter 설정, RX FIFO0 interrupt, main loop 출력
 *
 * 역할
 *   - bxCAN filter bank 0을 IDLIST 16-bit로 설정해 진단 관련 ID만 FIFO0로 받는다.
 *       0x7DF  OBD functional request (broadcast)
 *       0x7E0  OBD physical request + ISO-TP Flow Control (step 19~)
 *       0x6F0  test control / fault injection (step 13~)
 *   - RX FIFO0 interrupt에서 frame을 꺼내 one-slot mailbox에 복사한다.
 *   - main loop에서 mailbox를 비우고 UART1로 "RX 7DF [8] 02 01 05 ..." 형식으로 출력한다.
 *
 * 호출 흐름
 *   [main context]
 *     main() → can_rx_config_filter() → can_rx_start_irq() → while(1) can_rx_print_pending()
 *   [interrupt context]
 *     CAN1_RX0_IRQHandler() → HAL_CAN_IRQHandler() → HAL_CAN_RxFifo0MsgPendingCallback()
 *
 * Context 경계 (규칙)
 *   - interrupt context: FIFO에서 꺼내기, 복사, flag 세우기만 한다.
 *     UART 출력, HAL_Delay(), timeout이 있는 HAL 함수는 쓰지 않는다.
 *     (CAN1 RX0 priority 5 > SysTick 15 → callback 안에서는 tick이 멈춘다)
 *   - 공유 변수는 이 파일 안의 static volatile 변수뿐이다.
 *   - 순서로 동기화한다 (interrupt 잠금 없음):
 *       callback  : 복사 → s_rx_ready = 1 (마지막)
 *       main loop : 복사 → s_rx_ready = 0 (마지막)
 *
 * 제한 사항
 *   - mailbox가 한 칸이라 main loop가 출력하기 전에 다음 frame이 오면 버리고
 *     s_rx_dropped만 센다. 연속 frame 처리는 step 09에서 ring buffer로 바꾼다.
 *   - CAN2, FIFO1, extended ID는 쓰지 않는다.
 *
 * 관련 문서
 *   - docs/notes/05.md        filter 설계, 설계 결정
 *   - docs/post-codes.md      0x32 POST_CAN_FILTER_OK, 0x33 POST_CAN_RX_IRQ_OK
 *   - docs/architecture.md    module 위치 (AUTOSAR CanIf에 해당)
 */
#include "can_rx.h"
#include <string.h>

extern UART_HandleTypeDef huart1;

/* ISR → main loop 전달용 한 칸짜리 슬롯 (추후 ring buffer로 교체) */
static volatile uint8_t     s_rx_ready   = 0u;
static CAN_RxHeaderTypeDef  s_rx_header;
static uint8_t              s_rx_data[8];
static volatile uint32_t    s_rx_count   = 0u;   /* 받은 프레임 수 */
static volatile uint32_t    s_rx_dropped = 0u;   /* 출력 전에 덮어쓰지 않고 버린 수 */

static const char HEX[] = "0123456789ABCDEF";

/**
 * @brief  Filter bank 0 설정 (IDLIST, 16-bit, FIFO0).
 * @note   ID는 16-bit slot의 STID 자리(bit 15:5)에 넣어야 하므로 << 5.
 *         빈 slot에 0을 넣으면 ID 0x000이 통과하므로 0x7E0을 중복으로 넣는다.
 * @retval HAL_OK / HAL_ERROR (main에서 Error_Handler → POST 31에서 멈춤)
 */
HAL_StatusTypeDef can_rx_config_filter(CAN_HandleTypeDef *hcan)
{
  CAN_FilterTypeDef f = {0};

  f.FilterBank           = 0;
  f.FilterMode           = CAN_FILTERMODE_IDLIST;
  f.FilterScale          = CAN_FILTERSCALE_16BIT;
  f.FilterIdHigh         = CAN_ID_OBD_FUNCTIONAL << 5;   /* 0xFBE0 */
  f.FilterIdLow          = CAN_ID_OBD_PHYSICAL   << 5;   /* 0xFC00 */
  f.FilterMaskIdHigh     = CAN_ID_TEST_CONTROL   << 5;   /* 0xDE00 */
  f.FilterMaskIdLow      = CAN_ID_OBD_PHYSICAL   << 5;   /* spare: 0이면 ID 0x000을 받으므로 중복 */
  f.FilterFIFOAssignment = CAN_FILTER_FIFO0;
  f.FilterActivation     = CAN_FILTER_ENABLE;
  f.SlaveStartFilterBank = 14;

  return HAL_CAN_ConfigFilter(hcan, &f);
}

/**
 * @brief  bxCAN 쪽 RX FIFO0 message pending interrupt를 켠다.
 * @note   NVIC 쪽(CubeMX, priority 5)과 이 함수 둘 다 켜야 callback이 불린다.
 * @retval HAL_OK / HAL_ERROR (main에서 Error_Handler → POST 32에서 멈춤)
 */
HAL_StatusTypeDef can_rx_start_irq(CAN_HandleTypeDef *hcan)
{
  /* CAN 쪽 interrupt 켜기 (NVIC 쪽은 CubeMX가 HAL_CAN_MspInit에서 켬) */
  return HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
}

/**
 * @brief  [interrupt context] FIFO0 수신 callback. HAL weak 함수를 override.
 * @note   mailbox가 차 있어도 GetRxMessage는 먼저 한다.
 *         꺼내지 않으면 pending이 남아 handler가 계속 다시 불린다.
 *         s_rx_ready는 복사가 끝난 뒤 마지막에 세운다.
 */
/* HAL의 weak 함수를 다시 정의: FIFO 0에 프레임이 들어오면 불림 (interrupt 안) */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
  CAN_RxHeaderTypeDef h;
  uint8_t d[8];

  /* 먼저 꺼내야 FIFO 칸이 비워짐. 버리더라도 꺼내기는 해야 함 */
  if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &h, d) != HAL_OK) {
    return;
  }
  s_rx_count++;

  if (s_rx_ready) {            /* main loop가 아직 앞 프레임을 출력하지 않음 */
    s_rx_dropped++;
    return;
  }
  s_rx_header = h;
  memcpy(s_rx_data, d, sizeof s_rx_data);
  s_rx_ready = 1u;             /* 마지막에 flag: 데이터를 다 쓴 뒤에 "준비됨" */
}

static uint16_t put_hex(char *p, uint32_t v, int digits)
{
  for (int i = digits - 1; i >= 0; i--) {
    *p++ = HEX[(v >> (i * 4)) & 0xFu];
  }
  return (uint16_t)digits;
}

/**
 * @brief  [main context] mailbox에 frame이 있으면 UART1로 한 줄 출력.
 * @note   복사한 뒤에 s_rx_ready를 비운다. 복사하는 동안 온 frame은
 *         덮어쓰지 않고 drop된다. 출력은 지역 복사본으로 한다.
 *         main context라 HAL_UART_Transmit의 timeout(20 ms)이 동작한다.
 */
/* main loop에서 호출: 받은 프레임을 "RX 7DF [8] 02 01 05 …" 형식으로 출력 */
void can_rx_print_pending(void)
{
  CAN_RxHeaderTypeDef h;
  uint8_t  d[8];
  char     line[48];
  uint16_t n = 0;

  if (!s_rx_ready) {
    return;
  }
  h = s_rx_header;
  memcpy(d, s_rx_data, sizeof d);
  s_rx_ready = 0u;             /* 복사가 끝난 뒤에 슬롯 비우기 */

  line[n++] = 'R'; line[n++] = 'X'; line[n++] = ' ';
  n += put_hex(&line[n], h.StdId, 3);
  line[n++] = ' '; line[n++] = '[';
  line[n++] = (char)('0' + (h.DLC & 0x0Fu));
  line[n++] = ']';
  for (uint32_t i = 0; i < h.DLC && i < 8u; i++) {
    line[n++] = ' ';
    n += put_hex(&line[n], d[i], 2);
  }
  line[n++] = '\r'; line[n++] = '\n';

  HAL_UART_Transmit(&huart1, (uint8_t *)line, n, 20);
}