// Boots the real SofraLink binary with the default configuration (no flags, no frontend folder
// setting) and checks what a browser gets. POSIX only.
#include <cassert>

#ifdef _WIN32

int main() { return 77; } // skipped

#else

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

#include <httplib.h>

#include "TestDb.hpp"

using namespace sofralink;
namespace fs = std::filesystem;

namespace {

int freePort() {
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t length = sizeof(address);
    const bool bound = bind(fd, reinterpret_cast<sockaddr*>(&address), length) == 0 &&
                       getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0;
    close(fd);
    return bound ? ntohs(address.sin_port) : -1;
}

// One running copy of the application, killed when it goes out of scope.
class App {
public:
    explicit App(const fs::path& workingDirectory) : pid_(fork()) {
        if (pid_ != 0) return;
#ifdef __linux__
        prctl(PR_SET_PDEATHSIG, SIGKILL); // a failed assert must not leave a server behind
#endif
        if (chdir(workingDirectory.c_str()) == 0) {
            execl(SOFRALINK_BINARY, SOFRALINK_BINARY, static_cast<char*>(nullptr));
        }
        _exit(127);
    }
    ~App() {
        if (running()) {
            kill(pid_, SIGKILL);
            waitpid(pid_, &status_, 0);
        }
    }
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    bool running() {
        if (!exited_) exited_ = waitpid(pid_, &status_, WNOHANG) == pid_;
        return !exited_;
    }
    // True if the process ends by itself, with a failure, within ten seconds.
    bool failsToStart() {
        for (int i = 0; i < 200 && running(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return !running() && WIFEXITED(status_) && WEXITSTATUS(status_) != 0;
    }

private:
    pid_t pid_;
    int status_ = 0;
    bool exited_ = false;
};

} // namespace

int main() {
    const test::TempSchema schema;

    // A folder with the pages and migrations but no .env, like a fresh copy of the project.
    const fs::path directory = fs::temp_directory_path() / ("sofralink-boot-" + schema.name());
    fs::create_directories(directory);
    fs::create_directory_symlink(fs::path(SOFRALINK_SOURCE_DIR) / "frontend", directory / "frontend");
    fs::create_directory_symlink(fs::path(SOFRALINK_SOURCE_DIR) / "db", directory / "db");

    const int port = freePort();
    assert(port > 0);
    const std::string databaseUrl = schema.url() + (schema.url().find('?') == std::string::npos ? "?" : "&") +
                                    "options=-csearch_path%3D" + schema.name();
    for (const char* name : {"APP_HOST", "APP_BASE_URL", "APP_FRONTEND_DIR", "APP_MIGRATIONS_DIR", "SMS_DRIVER"}) {
        unsetenv(name);
    }
    setenv("DATABASE_URL", databaseUrl.c_str(), 1);
    setenv("APP_PORT", std::to_string(port).c_str(), 1);

    {
        App app(directory);
        httplib::Client client("127.0.0.1", port);
        bool ready = false;
        for (int i = 0; i < 200 && !ready && app.running(); ++i) {
            ready = static_cast<bool>(client.Get("/api/health"));
            if (!ready) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        assert(ready);

        const auto login = client.Get("/login");
        assert(login && login->status == 200);
        assert(login->get_header_value("Content-Type").find("text/html") == 0);
        assert(login->body.find("<html") != std::string::npos);

        const auto home = client.Get("/");
        assert(home && home->status == 302 && home->get_header_value("Location") == "/login");

        const auto signup = client.Get("/signup");
        assert(signup && signup->status == 200);
        const auto style = client.Get("/assets/css/base.css");
        assert(style && style->status == 200);

        // A second copy must refuse the port. If both listen, requests are split between them and
        // an old build left running answers some of them.
        App second(directory);
        assert(second.failsToStart());
    }

    fs::remove_all(directory);
    return 0;
}

#endif
