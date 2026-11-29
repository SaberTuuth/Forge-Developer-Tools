
#include "passwordhasher.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>

#include <charconv>
#include <stdexcept>
#include <vector>

static constexpr const char* Scheme = "pbkdf2_sha256";
static constexpr std::size_t SaltBytes = 16;
static constexpr std::size_t HashBytes = 32;

static std::vector<unsigned char> RandomBytes(std::size_t count)
{
    std::vector<unsigned char> bytes(count);
    NTSTATUS status = BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status))
        throw std::runtime_error("BCryptGenRandom failed");
    return bytes;
}

static std::string ToHex(const std::vector<unsigned char>& bytes)
{
    static constexpr char Digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (unsigned char b : bytes)
    {
        hex.push_back(Digits[b >> 4]);
        hex.push_back(Digits[b & 0x0F]);
    }
    return hex;
}

static bool FromHex(const std::string& hex, std::vector<unsigned char>& out)
{
    if (hex.size() % 2 != 0)
        return false;
    out.resize(hex.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        auto result = std::from_chars(hex.data() + i * 2, hex.data() + i * 2 + 2, out[i], 16);
        if (result.ec != std::errc{} || result.ptr != hex.data() + i * 2 + 2)
            return false;
    }
    return true;
}

static std::vector<unsigned char> Pbkdf2(const std::string& password, const std::vector<unsigned char>& salt, unsigned iterations, std::size_t length)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        throw std::runtime_error("BCryptOpenAlgorithmProvider failed");

    std::vector<unsigned char> key(length);
    NTSTATUS status = BCryptDeriveKeyPBKDF2(
        alg,
        reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())), static_cast<ULONG>(password.size()),
        const_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()),
        iterations,
        key.data(), static_cast<ULONG>(key.size()),
        0);
    BCryptCloseAlgorithmProvider(alg, 0);

    if (!BCRYPT_SUCCESS(status))
        throw std::runtime_error("BCryptDeriveKeyPBKDF2 failed");
    return key;
}

std::string PasswordHasher::Hash(const std::string& password)
{
    auto salt = RandomBytes(SaltBytes);
    auto hash = Pbkdf2(password, salt, Iterations, HashBytes);
    return std::string(Scheme) + "$" + std::to_string(Iterations) + "$" + ToHex(salt) + "$" + ToHex(hash);
}

bool PasswordHasher::Verify(const std::string& password, const std::string& stored)
{
    // Split "scheme$iterations$salt$hash"
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (std::size_t pos; (pos = stored.find('$', start)) != std::string::npos; start = pos + 1)
        parts.push_back(stored.substr(start, pos - start));
    parts.push_back(stored.substr(start));

    if (parts.size() != 4 || parts[0] != Scheme)
        return false;

    unsigned iterations = 0;
    auto [ptr, ec] = std::from_chars(parts[1].data(), parts[1].data() + parts[1].size(), iterations);
    if (ec != std::errc{} || ptr != parts[1].data() + parts[1].size() || iterations == 0)
        return false;

    std::vector<unsigned char> salt, expected;
    if (!FromHex(parts[2], salt) || !FromHex(parts[3], expected) || salt.empty() || expected.empty())
        return false;

    auto actual = Pbkdf2(password, salt, iterations, expected.size());

    // Compare every byte so timing doesn't reveal how much of the hash matched.
    unsigned char diff = 0;
    for (std::size_t i = 0; i < expected.size(); ++i)
        diff |= actual[i] ^ expected[i];
    return diff == 0;
}

std::string GenerateSecureToken(std::size_t byteCount)
{
    return ToHex(RandomBytes(byteCount));
}
