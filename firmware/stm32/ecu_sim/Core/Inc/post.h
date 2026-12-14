#ifndef POST_H
#define POST_H

#include <stdint.h>

/* 진행 코드 (docs/post-codes.md) */

#define POST_RESET 0x01u          /* main() 진입 */
#define POST_HAL_OK 0x02u         /* HAL_Init() 완료 */
#define POST_CLOCK_OK 0x03u       /* SystemClock_Config() 완료 */
#define POST_GPIO_OK 0x10u        /* MX_GPIO_Init() 완료 */
#define POST_UART_OK 0x11u        /* MX_USART1_UART_Init() 완료 */
#define POST_SELFTEST_START 0x20u /* 계획 */
#define POST_FLASH_CRC_OK 0x21u   /* 계획 */
#define POST_DTC_AREA_OK 0x22u    /* 계획 */
#define POST_CAN_INIT_OK 0x30u    /* MX_CAN1_Init() 완료 */
#define POST_CAN_START_OK 0x31u   /* HAL_CAN_Start() 완료 */
#define POST_BOOT_DONE 0xAAu      /* 부팅 완료 */

/* 에러 코드: 0xE0 + 실패한 단계의 앞자리 */

#define POST_ERR_BASE 0xE0u

void post_code(uint8_t code);   /* 코드 하나를 기록하고 출력 (UART 전이면 보관) */
void post_phase(uint8_t phase); /* 지금 들어가는 단계(앞자리)를 표시. 출력 없음 */
void post_error(void);          /* 0xE0 + 현재 단계를 출력 (Error_Handler에서 호출) */
uint8_t post_last(void);        /* 마지막으로 기록한 코드 */

#endif /* POST_H */