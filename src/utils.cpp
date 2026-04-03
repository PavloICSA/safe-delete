#include "utils.h"
#include <random>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <ctime>
#include <fstream>
#include <cstdlib>
#include <string>

std::string generateUUID() {
    // Simple, dependency‑free unique ID: two random 64‑bit blocks.
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dis(0, 0xFFFFFFFFFFFFFFFFULL);

    uint64_t high = dis(gen);
    uint64_t low = dis(gen);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << high
        << "-" << std::setw(16) << low;
    return oss.str();
}

std::filesystem::path getTrashRoot() {
    // Keep trash local to the user: ~/.safe-trash
    const char* home = std::getenv("HOME");
    if (!home) {
        throw std::runtime_error("HOME environment variable not set");
    }
    return std::filesystem::path(home) / ".safe-trash";
}

void writeMeta(const std::filesystem::path& dir, const TrashItem& item) {
    // Plain‑text metadata: easy to read, easy to debug, no extra libs.
    std::ofstream out(dir / "meta.txt");

    out << "id: " << item.id << "\n"
        << "original_path: " << item.original_path << "\n"
        << "trashed_at: " << item.trashed_at << "\n"
        << "permissions: " << item.permissions_str << "\n"
        << "uid: " << item.uid << "\n"
        << "gid: " << item.gid << "\n"
        << "is_symlink: " << (item.is_symlink ? "1" : "0") << "\n";

    if (item.is_symlink) {
        out << "symlink_target: " << item.symlink_target << "\n";
    }

    out << "size_bytes: " << item.size_bytes << "\n";
}

TrashItem readMeta(const std::filesystem::path& dir) {
    // Parse meta.txt back into a TrashItem.
    TrashItem item;
    std::ifstream in(dir / "meta.txt");
    
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open meta.txt");
    }
    
    std::string line;
    while (std::getline(in, line)) {
        size_t colon_pos = line.find(':');
        if (colon_pos != std::string::npos) {
            std::string key = line.substr(0, colon_pos);
            std::string value = line.substr(colon_pos + 2); // skip ": "
            
            if (key == "id") {
                item.id = value;
            } else if (key == "original_path") {
                item.original_path = value;
            } else if (key == "trashed_at") {
                item.trashed_at = value;
            } else if (key == "permissions") {
                item.permissions_str = value;
            } else if (key == "uid") {
                item.uid = std::stoi(value);
            } else if (key == "gid") {
                item.gid = std::stoi(value);
            } else if (key == "is_symlink") {
                item.is_symlink = (value == "1");
            } else if (key == "symlink_target") {
                item.symlink_target = value;
            } else if (key == "size_bytes") {
                item.size_bytes = std::stoull(value);
            }
        }
    }
    
    return item;
}

std::string getCurrentISOTime() {
    // Consistent, UTC timestamp for metadata.
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss.imbue(std::locale::classic());
    ss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ");
    return ss.str();
}
