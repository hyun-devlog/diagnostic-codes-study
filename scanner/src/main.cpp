/**
 * @file    main.cpp
 * @brief   scanner 진입점.
 *          step 06: decodeDtc() 동작을 눈으로 확인하는 임시 main.
 *          step 16~18: CAN RAW socket + CLI로 교체 예정.
 */
#include <cstdint>
#include <cstdio>

#include "dtc.hpp"

int main()
{
  const std::uint16_t samples[] = {
    0x0301,  // P0301  1번 실린더 실화
    0x0133,  // P0133
    0x4100,  // C0100
    0x9234,  // B1234
    0xC123,  // U0123
    0x0000,  // P0000  (실제 DTC로 쓰지 않음)
  };

  for (std::uint16_t code : samples)
  {
    std::printf("0x%04X -> %s\n", static_cast<unsigned>(code), dtc::decodeDtc(code).c_str());
  }
  return 0;
}