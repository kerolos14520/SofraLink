#include <cassert>
#include <string>

#include "sofralink/security/CommonPasswords.hpp"
#include "sofralink/security/PasswordHasher.hpp"
#include "sofralink/security/Phone.hpp"
#include "sofralink/security/Tokens.hpp"

using namespace sofralink;

int main() {
    const PasswordHasher hasher(PasswordCost::minimal());
    const std::string hash = hasher.hash("correct horse battery");
    assert(hash.rfind("$argon2id$", 0) == 0);
    assert(hash != hasher.hash("correct horse battery")); // salted
    assert(hasher.verify(hash, "correct horse battery"));
    assert(!hasher.verify(hash, "correct horse batterY"));
    assert(!hasher.verify("not a hash", "x"));
    assert(!hasher.needsRehash(hash));
    assert(PasswordHasher().needsRehash(hash)); // cost changed

    for (const char* input : {"01012345678", "+201012345678", "00201012345678", "201012345678",
                              "010 1234-5678", "\xD9\xA0\xD9\xA1\xD9\xA0" "12345678"}) {
        assert(normalizeEgyptianMobile(input) == "+201012345678");
    }
    for (const char* input : {"", "0101234567", "010123456789", "01312345678", "0223456789",
                              "+12025550123", "01o12345678", "1012345678", "0101234567+8"}) {
        assert(!normalizeEgyptianMobile(input));
    }
    assert(maskPhone("+201012345123") == "+20 10•••••123");

    const std::string token = randomToken();
    assert(token.size() == 43 && token != randomToken());
    assert(randomDigits(6).size() == 6);
    assert(randomDigits(32).find_first_not_of("0123456789") == std::string::npos);
    assert(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    assert(constantTimeEquals("abc", "abc"));
    assert(!constantTimeEquals("abc", "abd") && !constantTimeEquals("abc", "ab"));

    assert(isCommonPassword("1234567890") && isCommonPassword("QwertyUiop"));
    assert(!isCommonPassword("correct horse battery"));
    return 0;
}
