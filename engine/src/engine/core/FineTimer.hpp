#pragma once

#include "engine/core/NonCopyable.hpp"

namespace ocean {

// While one exists, the program sleeps to the millisecond. Windows otherwise wakes it up to
// 16 ms late, which is a whole step of the server. Elsewhere it does nothing.
class FineTimer : NonMovable {
public:
    FineTimer();
    ~FineTimer();
};

} // namespace ocean
