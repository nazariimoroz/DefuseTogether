#include <drogon/drogon.h>

#include <filesystem>
#include <iostream>

namespace {

std::filesystem::path resolveWebRoot() {
    // Look for the `web/` directory by walking up from the executable
    // (build/.../bin/defuse_server) and from the current working dir.
    namespace fs = std::filesystem;

    const auto candidates = {
        fs::current_path() / "web",
        fs::current_path() / ".." / "web",
        fs::current_path() / ".." / ".." / "web",
        fs::current_path() / ".." / ".." / ".." / "web",
    };

    for (const auto& candidate : candidates) {
        std::error_code ec;
        if (fs::exists(candidate / "index.html", ec)) {
            return fs::canonical(candidate, ec);
        }
    }
    return fs::current_path() / "web";
}

}  // namespace

int main() {
    const auto webRoot = resolveWebRoot();
    std::cout << "[defuse] serving static files from: " << webRoot << '\n';

    auto& app = drogon::app();
    app.setLogLevel(trantor::Logger::kInfo)
        .addListener("0.0.0.0", 8080)
        .setDocumentRoot(webRoot.string())
        .setHomePage("index.html")
        .setUploadPath("/tmp")
        .setThreadNum(0);  // 0 = std::thread::hardware_concurrency()

    std::cout << "[defuse] listening on http://0.0.0.0:8080\n";
    app.run();
    return 0;
}
