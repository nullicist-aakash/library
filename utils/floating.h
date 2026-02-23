#pragma once
#include <cmath>

namespace utils {
    constexpr bool lossless_double_to_float(double d)
    {
        const float f = static_cast<float>(d);

        // Allow NaN (all NaNs remain NaN)
        if (std::isnan(d))
            return std::isnan(f);

        // Allow infinity (must stay same sign)
        if (std::isinf(d))
            return std::isinf(f) && (std::signbit(d) == std::signbit(f));

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wfloat-equal"
        // For finite numbers: must round-trip exactly
        return static_cast<double>(f) == d;
#pragma GCC diagnostic pop
    }
}
