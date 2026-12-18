/**
 * @file    dtc.hpp
 * @brief   DTC 변환 (OBD-II 2바이트 ↔ "P0301" 문자열). 순수 계산, CAN·HW 의존 없음.
 *
 * 형식
 *   bit 15~14  계통      00=P 01=C 10=B 11=U
 *   bit 13~12  숫자1     0~3
 *   bit 11~0   숫자2~4   16진수 3자리
 *
 * scanner(진단기)와 test_dtc(GoogleTest)가 같은 dtc library를 링크한다.
 */
#pragma once

#include <cstdint>
#include <string>

namespace dtc
{

/**
 * @brief  2바이트 DTC 값을 5글자 문자열로 바꾼다.
 * @param  code  high byte가 상위 8 bit인 16 bit 값 (예: 0x0301)
 * @return "P0301" 같은 5글자. 모든 16 bit 값이 유효하므로 실패하지 않는다.
 */
std::string decodeDtc(std::uint16_t code);

}  // namespace dtc