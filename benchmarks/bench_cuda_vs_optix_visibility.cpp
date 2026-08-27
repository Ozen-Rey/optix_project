#include <iostream>

int main() {
#if defined(RTCO_HAS_OPTIX)
  std::cout << "OptiX visibility benchmark scaffold: build GAS, launch visibility rays, compare CPU baseline.\n";
#else
  std::cout << "OptiX unavailable: CPU geometry baseline remains the correctness oracle.\n";
#endif
}

