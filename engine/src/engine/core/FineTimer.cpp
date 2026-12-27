#include "engine/core/FineTimer.hpp"

#if defined(_WIN32)
// windows.h must come first
#include <windows.h>

#include <timeapi.h>
#endif

namespace ocean {

#if defined(_WIN32)
FineTimer::FineTimer() { timeBeginPeriod(1); }
FineTimer::~FineTimer() { timeEndPeriod(1); }
#else
FineTimer::FineTimer() = default;
FineTimer::~FineTimer() = default;
#endif

} // namespace ocean
