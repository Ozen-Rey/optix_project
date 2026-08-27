#include <iostream>

int main() {
#if defined(RTCO_HAS_OPTIX)
  std::cout << "OptiX headers and device programs are build-checked; runtime visibility benchmark is not implemented.\n";
#else
  std::cout << "OptiX unavailable: CPU geometry baseline remains the correctness oracle.\n";
#endif
}
