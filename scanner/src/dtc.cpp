/**
 * @file    dtc.cpp
 * @brief   DTC 변환 구현. 49(shift + mask) 참고.
 */
#include "dtc.hpp"

namespace dtc
{

namespace
{
// bit 15~14 값(0~3)을 index로 쓰는 계통 문자
constexpr char kSystem[] = { 'P', 'C', 'B', 'U' };

// 4 bit 값(0~15)을 index로 쓰는 16진수 문자 (대문자)
constexpr char kHex[] = "0123456789ABCDEF";
}  // namespace

std::string decodeDtc(std::uint16_t code)
{
  std::string s(5, '0');  // 5자리 미리 만들어두기 (결과값으로 반환할 것)

  s[0] = kSystem[(code >> 14) & 0x3u];  // 계통   P/C/B/U
  s[1] = kHex[(code >> 12) & 0x3u];     // 숫자1  0~3
  s[2] = kHex[(code >> 8) & 0xFu];      // 숫자2
  s[3] = kHex[(code >> 4) & 0xFu];      // 숫자3
  s[4] = kHex[code & 0xFu];             // 숫자4

  return s;
}

}  // namespace dtc