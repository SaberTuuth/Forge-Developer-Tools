#pragma once

#include <cstddef>
#include <string>

// Salted PBKDF2-HMAC-SHA256 password hashing (Windows CNG).
// Stored format: "pbkdf2_sha256$<iterations>$<salt hex>$<hash hex>"
class PasswordHasher
{
public:
    static constexpr unsigned Iterations = 600000; // OWASP 2023+ recommendation for PBKDF2-SHA256

    static std::string Hash(const std::string& password);

    // Constant-time check. Returns false (never throws) for malformed stored values.
    static bool Verify(const std::string& password, const std::string& stored);
};

// Cryptographically secure random bytes, hex-encoded (2 chars per byte). Used for session tokens.
std::string GenerateSecureToken(std::size_t byteCount = 32);
