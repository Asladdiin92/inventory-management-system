#ifndef MONEY_CENTS_H
#define MONEY_CENTS_H

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

/**
 * Exact integer minor-unit money math (1 unit = 100 santim/cents).
 * Eliminates floating-point drift across POS totals, tax, discounts,
 * customer receivables, COGS, profit, and cash-register reconciliation.
 */
namespace MoneyCents {

using Cents = long long;

inline Cents fromDouble(double value) {
    return static_cast<Cents>(std::llround(value * 100.0));
}

inline double toDouble(Cents cents) {
    return static_cast<double>(cents) / 100.0;
}

inline Cents mulBps(Cents amount, int basisPoints) {
    // 1% = 100 bps; rounded half-up away from zero
    const bool neg = (amount < 0) ^ (basisPoints < 0);
    const unsigned long long absAmt = static_cast<unsigned long long>(amount < 0 ? -amount : amount);
    const unsigned long long absBps = static_cast<unsigned long long>(basisPoints < 0 ? -basisPoints : basisPoints);
    const unsigned long long prod = absAmt * absBps + 5000ULL;
    const Cents res = static_cast<Cents>(prod / 10000ULL);
    return neg ? -res : res;
}

inline Cents percentOf(Cents amount, double percent) {
    const int bps = static_cast<int>(std::llround(percent * 100.0));
    return mulBps(amount, bps);
}

inline std::string formatPlain(Cents cents) {
    const bool neg = cents < 0;
    const unsigned long long absVal = static_cast<unsigned long long>(neg ? -cents : cents);
    const unsigned long long whole = absVal / 100ULL;
    const unsigned long long frac = absVal % 100ULL;
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "%s%llu.%02llu", neg ? "-" : "", whole, frac);
    return buf;
}

inline std::string formatWithCurrency(const std::string& currency, Cents cents, bool compact = false) {
    if (compact) {
        const double d = toDouble(cents);
        if (std::fabs(d) >= 1000000.0) {
            char b[64]{};
            std::snprintf(b, sizeof(b), "%s %.1fM", currency.c_str(), d / 1000000.0);
            return b;
        }
        if (std::fabs(d) >= 1000.0) {
            char b[64]{};
            std::snprintf(b, sizeof(b), "%s %.1fK", currency.c_str(), d / 1000.0);
            return b;
        }
    }
    const bool neg = cents < 0;
    const unsigned long long absVal = static_cast<unsigned long long>(neg ? -cents : cents);
    const std::string wholeStr = std::to_string(absVal / 100ULL);
    const unsigned long long frac = absVal % 100ULL;
    std::string grouped;
    for (std::size_t i = 0; i < wholeStr.size(); ++i) {
        if (i > 0 && (wholeStr.size() - i) % 3 == 0) grouped.push_back(',');
        grouped.push_back(wholeStr[i]);
    }
    char fracBuf[8]{};
    std::snprintf(fracBuf, sizeof(fracBuf), ".%02llu", frac);
    return (neg ? "-" : "") + currency + " " + grouped + fracBuf;
}

struct PaymentSplit {
    Cents appliedCents = 0;
    Cents changeToReturnCents = 0;
    Cents remainingDebtCents = 0;
};

inline PaymentSplit calculatePaymentSplit(Cents paidCents, Cents currentDebtCents) {
    PaymentSplit s;
    const Cents safePaid = std::max<Cents>(0, paidCents);
    const Cents safeDebt = std::max<Cents>(0, currentDebtCents);
    if (safePaid >= safeDebt) {
        s.appliedCents = safeDebt;
        s.changeToReturnCents = safePaid - safeDebt;
        s.remainingDebtCents = 0;
    } else {
        s.appliedCents = safePaid;
        s.changeToReturnCents = 0;
        s.remainingDebtCents = safeDebt - safePaid;
    }
    return s;
}

} // namespace MoneyCents

namespace SecurityUtil {

inline std::uint32_t rotr(std::uint32_t x, std::uint32_t n) {
    return (x >> n) | (x << (32 - n));
}

/**
 * Self-contained FIPS 180-4 SHA-256 (zero external libraries).
 */
inline std::string sha256Hex(const std::string& input) {
    static constexpr std::array<std::uint32_t, 64> k = {
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
    };

    std::string data = input;
    const std::uint64_t bitLen = static_cast<std::uint64_t>(data.size()) * 8ULL;
    data.push_back(static_cast<char>(0x80));
    while ((data.size() % 64) != 56) data.push_back('\0');
    for (int i = 7; i >= 0; --i) {
        data.push_back(static_cast<char>((bitLen >> (i * 8)) & 0xFF));
    }

    std::uint32_t h[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };

    for (std::size_t off = 0; off < data.size(); off += 64) {
        std::uint32_t w[64]{};
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(static_cast<unsigned char>(data[off + i * 4])) << 24) |
                   (static_cast<std::uint32_t>(static_cast<unsigned char>(data[off + i * 4 + 1])) << 16) |
                   (static_cast<std::uint32_t>(static_cast<unsigned char>(data[off + i * 4 + 2])) << 8) |
                   (static_cast<std::uint32_t>(static_cast<unsigned char>(data[off + i * 4 + 3])));
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a=h[0], b=h[1], c=h[2], d=h[3], e=h[4], f=h[5], g=h[6], hh=h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t t1 = hh + S1 + ch + k[static_cast<std::size_t>(i)] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }

    char out[65]{};
    for (int i = 0; i < 8; ++i) std::snprintf(out + i * 8, 9, "%08x", h[i]);
    return out;
}

inline std::string hashPassword(const std::string& salt, const std::string& password) {
    return sha256Hex(salt + ":" + password + ":INVENTO2027");
}

inline std::string normalizeEthiopianPhone(const std::string& raw) {
    std::string digits;
    for (unsigned char c : raw) {
        if (std::isdigit(c)) digits.push_back(static_cast<char>(c));
    }
    if (digits.size() == 12 && digits.rfind("251", 0) == 0) {
        digits = "0" + digits.substr(3);
    } else if (digits.size() == 9 && (digits[0] == '9' || digits[0] == '7')) {
        digits = "0" + digits;
    }
    return digits;
}

inline std::string normalizeNameKey(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw) {
        if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

/**
 * Atomic file writer: writes to filename.tmp, flushes, closes, then atomically
 * replaces the destination file so crashes never leave half-written data.
 */
inline bool writeFileAtomic(const std::string& filename, const std::string& contents, std::string& error) {
    error.clear();
    const std::string tmpPath = filename + ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "Could not open temporary file for writing: " + tmpPath;
            return false;
        }
        out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        out.flush();
        if (!out.good()) {
            error = "Failed writing temporary file: " + tmpPath;
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmpPath, filename, ec);
    if (ec) {
        // On Windows, rename can fail if destination exists on older stdlibs; remove + retry safely
        std::error_code ec2;
        std::filesystem::remove(filename, ec2);
        ec.clear();
        std::filesystem::rename(tmpPath, filename, ec);
        if (ec) {
            error = "Could not commit file atomically: " + filename;
            return false;
        }
    }
    return true;
}

} // namespace SecurityUtil

#endif // MONEY_CENTS_H
