#ifndef CAN_RX_H
#define CAN_RX_H

#include <stdint.h>
#include "main.h"

/* 받을 CAN ID (docs/notes/05.md ③) */
#define CAN_ID_OBD_FUNCTIONAL 0x7DFu /* functional addressing request */
#define CAN_ID_OBD_PHYSICAL 0x7E0u   /* physical addressing request, ISO-TP Flow Control */
#define CAN_ID_TEST_CONTROL 0x6F0u   /* fault injection */

HAL_StatusTypeDef can_rx_config_filter(CAN_HandleTypeDef* hcan);
HAL_StatusTypeDef can_rx_start_irq(CAN_HandleTypeDef* hcan);
void can_rx_print_pending(void); /* main loop에서 호출 */

#endif /* CAN_RX_H */