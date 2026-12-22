/* The desktop update check: one HTTPS GET for the latest release, on its own
 * thread, through the system's libcurl.
 *
 * The library is loaded when the check runs. Linked in, the program would not
 * start where it is missing; found at build time, whether players get the check
 * depended on what the build machine had (docs/issues/0064). Without it the
 * check reports that it cannot run (update_check.h's rule). */
#include "platform/update_transport.h"

#include "port/update_check.h"

#include <SDL3/SDL_loadso.h>
#include <lucent/version.h>

#include <array>
#include <cstddef>
#include <string>
#include <thread>

namespace {

/* The few names of curl/curl.h used here. libcurl keeps their values and the
 * calls' signatures for as long as the library is called libcurl.so.4. */
struct CurlHandle;
enum CurlOption : int {
    kUrl = 10002,
    kWriteFunction = 20011,
    kWriteData = 10001,
    kFollowLocation = 52,
    kTimeout = 13,
    kUserAgent = 10018,
    kNoSignal = 99
};
constexpr int kResponseCode = 0x200002;

struct Curl {
    CurlHandle *(*easy_init)() = nullptr;
    int (*easy_setopt)(CurlHandle *, int, ...) = nullptr;
    int (*easy_perform)(CurlHandle *) = nullptr;
    int (*easy_getinfo)(CurlHandle *, int, ...) = nullptr;
    void (*easy_cleanup)(CurlHandle *) = nullptr;
    const char *(*easy_strerror)(int) = nullptr;
};

template <typename Function>
bool find(SDL_SharedObject *library, const char *name, Function &function) {
    function = reinterpret_cast<Function>(SDL_LoadFunction(library, name));
    return function != nullptr;
}

/* The library stays loaded: the thread that asked for it may still be in it. */
bool load_curl(Curl &curl) {
#ifdef __APPLE__
    constexpr std::array kNames = {"/usr/lib/libcurl.4.dylib"};
#else
    // Debian and Ubuntu keep a second build of it under the other name.
    constexpr std::array kNames = {"libcurl.so.4", "libcurl-gnutls.so.4"};
#endif
    for (const char *name : kNames) {
        SDL_SharedObject *library = SDL_LoadObject(name);
        if (library != nullptr && find(library, "curl_easy_init", curl.easy_init) &&
            find(library, "curl_easy_setopt", curl.easy_setopt) &&
            find(library, "curl_easy_perform", curl.easy_perform) &&
            find(library, "curl_easy_getinfo", curl.easy_getinfo) &&
            find(library, "curl_easy_cleanup", curl.easy_cleanup) &&
            find(library, "curl_easy_strerror", curl.easy_strerror)) {
            return true;
        }
    }
    return false;
}

constexpr long kTimeoutSeconds = 10;

std::size_t collect(char *data, std::size_t size, std::size_t count, void *userdata) {
    auto *body = static_cast<std::string *>(userdata);
    body->append(data, size * count);
    return size * count;
}

void run_check() {
    Curl curl;
    if (!load_curl(curl)) {
        pc_update_report(nullptr, "this system has no libcurl");
        return;
    }
    std::string body;
    CurlHandle *handle = curl.easy_init();
    if (handle == nullptr) {
        pc_update_report(nullptr, "could not start an HTTP request");
        return;
    }
    curl.easy_setopt(handle, kUrl, pc_update_release_url());
    curl.easy_setopt(handle, kWriteFunction, collect);
    curl.easy_setopt(handle, kWriteData, &body);
    curl.easy_setopt(handle, kFollowLocation, 1L);
    curl.easy_setopt(handle, kTimeout, kTimeoutSeconds);
    curl.easy_setopt(handle, kNoSignal, 1L); // the game's threads share the process
    curl.easy_setopt(handle, kUserAgent, "benefactor-update-check");
    const int result = curl.easy_perform(handle);
    long status = 0;
    curl.easy_getinfo(handle, kResponseCode, &status);
    curl.easy_cleanup(handle);

    if (result != 0) {
        pc_update_report(nullptr, curl.easy_strerror(result));
        return;
    }
    if (status != 200) {
        pc_update_report_refused(static_cast<int>(status));
        return;
    }
    const auto tag = lucent::version::tag_from_release_json(body);
    if (!tag.has_value()) {
        pc_update_report(nullptr, "no release tag in the response");
        return;
    }
    pc_update_report(tag->c_str(), nullptr);
}

} // namespace

/* Called once per launch, by platform_update_check_start(). Detached on purpose:
 * the check outlives the call site and its only result is handed to
 * pc_update_report(), which the main thread adopts. */
extern "C" void platform_update_check_begin(void) {
    std::thread(run_check).detach();
}
