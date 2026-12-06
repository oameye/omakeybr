#include "rng.h"

#include <cmath>

int32_t jsToInt32(double value) {
    if (!std::isfinite(value))
        return 0;
    double d = std::fmod(std::trunc(value), 4294967296.0);
    if (d < 0)
        d += 4294967296.0;
    return static_cast<int32_t>(static_cast<uint32_t>(d));
}

Lcg::Lcg(double seed) : m_x(jsToInt32(seed) ^ 0x3fc28cf6) {}

double Lcg::operator()() {
    // JavaScript computes a * x in doubles, rounding once for the product and
    // once for the sum, before `&` truncates; volatile keeps the compiler from
    // fusing the two roundings into one.
    volatile double product = 1103515245.0 * static_cast<double>(m_x);
    volatile double sum = product + 12345.0;
    m_x = jsToInt32(sum) & 0x7fffffff;
    return m_x / 2147483648.0;
}

XorShift128Plus::XorShift128Plus(double seed) {
    const uint32_t s = static_cast<uint32_t>(jsToInt32(seed));
    m_s0lo = s ^ 0x1f9d38afu;
    m_s0hi = s ^ 0xaf410049u;
    m_s1lo = s ^ 0xbd21e214u;
    m_s1hi = s ^ 0xd19d592cu;
}

double XorShift128Plus::operator()() {
    uint32_t s1hi = m_s0hi, s1lo = m_s0lo;
    const uint32_t s0hi = m_s1hi, s0lo = m_s1lo;
    m_s0hi = s0hi;
    m_s0lo = s0lo;
    uint32_t thi = (s1hi << 23) | (s1lo >> 9), tlo = s1lo << 23;
    s1hi ^= thi;
    s1lo ^= tlo;
    thi = s1hi >> 17;
    tlo = (s1lo >> 17) | (s1hi << 15);
    s1hi ^= thi;
    s1lo ^= tlo;
    s1hi ^= s0hi;
    s1lo ^= s0lo;
    thi = s0hi >> 26;
    tlo = (s0lo >> 26) | (s0hi << 6);
    s1hi ^= thi;
    s1lo ^= tlo;
    m_s1hi = s1hi;
    m_s1lo = s1lo;
    return (static_cast<double>(m_s0hi >> 5) * 67108864.0 + static_cast<double>(m_s0lo >> 6)) * (1.0 / 9007199254740992.0);
}
