// Checks that libpqxx, libsodium and OpenSSL compile and link.
// The database round trip runs only when TEST_DATABASE_URL is set.
#include <cassert>
#include <cstdlib>
#include <iostream>

#include <openssl/opensslv.h>
#include <openssl/ssl.h>
#include <pqxx/pqxx>
#include <sodium.h>

int main() {
    assert(sodium_init() >= 0);
    assert(crypto_pwhash_STRBYTES > 0);

    SSL_CTX* context = SSL_CTX_new(TLS_client_method());
    assert(context != nullptr);
    SSL_CTX_free(context);

    const char* url = std::getenv("TEST_DATABASE_URL");
    if (url == nullptr || *url == '\0') {
        std::cout << "TEST_DATABASE_URL not set: database check skipped.\n";
        // Still reference libpqxx so that a broken link is caught without a database.
        assert(pqxx::to_string(1) == "1");
        return 0;
    }
    try {
        pqxx::connection connection{url};
        pqxx::work transaction{connection};
        assert(transaction.query_value<int>("SELECT 1") == 1);
        std::cout << "Database check passed.\n";
    } catch (const std::exception&) {
        // The exception text can include connection details, so it is not printed.
        std::cerr << "Could not query the database at TEST_DATABASE_URL.\n";
        return 1;
    }
    return 0;
}
