#include "trash_manager.h"
#include "utils.h"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <unistd.h>
#include <algorithm>
#include <sstream>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

// Helper for directory verification: count how many entries exist.
static std::uintmax_t count_entries(const fs::path& p) {
    std::error_code ec;
    std::uintmax_t count = 0;
    for (auto it = fs::recursive_directory_iterator(p, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        ++count;
    }
    return count;
}

std::string TrashManager::moveToTrash(const fs::path& src) {
    try {
        // Resolve the real path and prepare a unique trash folder.
        auto canonical = fs::canonical(src);
        auto uuid = generateUUID();
        auto trashRoot = getTrashRoot();
        auto trashDir = trashRoot / uuid;
        fs::create_directories(trashDir);

        auto destFile = trashDir / canonical.filename();

        // Copy based on file type (symlink, dir, or regular file).
        if (fs::is_symlink(canonical)) {
            fs::copy_symlink(canonical, destFile);
        } else if (fs::is_directory(canonical)) {
            fs::copy(canonical, destFile,
                     fs::copy_options::recursive |
                     fs::copy_options::copy_symlinks);

            // Preserve timestamps for everything inside.
            std::error_code ec;
            for (auto it = fs::recursive_directory_iterator(canonical, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec) break;
                fs::path rel = fs::relative(it->path(), canonical, ec);
                if (ec) continue;
                fs::path dst = destFile / rel;

                std::error_code ec2;
                auto t = fs::last_write_time(it->path(), ec2);
                if (!ec2) {
                    fs::last_write_time(dst, t, ec2);
                }
            }

            std::error_code ec3;
            auto troot = fs::last_write_time(canonical, ec3);
            if (!ec3) {
                fs::last_write_time(destFile, troot, ec3);
            }

        } else {
            fs::copy(canonical, destFile);

            // Preserve timestamp for a single file.
            std::error_code ec4;
            auto t = fs::last_write_time(canonical, ec4);
            if (!ec4) {
                fs::last_write_time(destFile, t, ec4);
            }
        }

        // Verify copy before deleting original.
        bool is_dir = fs::is_directory(canonical);
        if (!fs::exists(destFile)) {
            fs::remove_all(trashDir);
            throw std::runtime_error("Failed to copy file to trash");
        }

        if (!is_dir) {
            if (fs::file_size(destFile) != fs::file_size(canonical)) {
                fs::remove_all(trashDir);
                throw std::runtime_error("Failed to copy file to trash");
            }
        } else {
            auto src_count = count_entries(canonical);
            auto dst_count = count_entries(destFile);
            if (src_count != dst_count) {
                fs::remove_all(trashDir);
                throw std::runtime_error("Failed to copy directory to trash");
            }
        }

        // Safe to delete original now.
        fs::remove_all(canonical);

        // Capture ownership + permissions for metadata.
        uid_t uid = getuid();
        gid_t gid = getgid();

        auto perms = fs::status(destFile).permissions();
        std::ostringstream perm_ss;
        perm_ss << std::oct << (static_cast<unsigned>(perms) & 0777);

        writeMeta(trashDir, TrashItem{
            .id = uuid,
            .original_path = canonical.string(),
            .trashed_at = getCurrentISOTime(),
            .size_bytes = fs::is_directory(destFile) ? 0 : fs::file_size(destFile),
            .permissions_str = perm_ss.str(),
            .uid = uid,
            .gid = gid,
            .is_symlink = fs::is_symlink(canonical),
            .symlink_target = fs::is_symlink(canonical) ? fs::read_symlink(canonical).string() : ""
        });

        return uuid;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return "";
    }
}

std::vector<TrashItem> TrashManager::listTrash() {
    std::vector<TrashItem> items;
    auto trashRoot = getTrashRoot();

    if (!fs::exists(trashRoot)) {
        return items;
    }

    for (const auto& entry : fs::directory_iterator(trashRoot)) {
        if (entry.is_directory()) {
            try {
                auto metaPath = entry.path() / "meta.txt";
                if (fs::exists(metaPath)) {
                    TrashItem item = readMeta(entry.path());
                    items.push_back(item);
                } else {
                    std::cerr << "Warning: missing meta.txt in " << entry.path() << "\n";
                }
            } catch (const std::exception&) {
                std::cerr << "Warning: corrupted trash entry " << entry.path() << "\n";
                continue;
            }
        }
    }

    // Newest first.
    std::sort(items.begin(), items.end(), [](const TrashItem& a, const TrashItem& b) {
        return a.trashed_at > b.trashed_at;
    });

    return items;
}

bool TrashManager::restoreItem(const std::string& query) {
    auto trashRoot = getTrashRoot();
    if (!fs::exists(trashRoot)) {
        return false;
    }

    TrashItem foundItem;
    bool found = false;

    // First try exact ID.
    for (const auto& entry : fs::directory_iterator(trashRoot)) {
        if (!entry.is_directory()) continue;
        try {
            auto metaPath = entry.path() / "meta.txt";
            if (!fs::exists(metaPath)) continue;

            TrashItem item = readMeta(entry.path());
            if (item.id == query) {
                foundItem = item;
                found = true;
                break;
            }
        } catch (...) {
            continue;
        }
    }

    // Otherwise search by substring.
    std::vector<TrashItem> matches;
    if (!found) {
        for (const auto& entry : fs::directory_iterator(trashRoot)) {
            if (!entry.is_directory()) continue;
            try {
                auto metaPath = entry.path() / "meta.txt";
                if (!fs::exists(metaPath)) continue;

                TrashItem item = readMeta(entry.path());
                if (item.original_path.find(query) != std::string::npos) {
                    matches.push_back(item);
                }
            } catch (...) {
                continue;
            }
        }
    }

    if (!found && matches.empty()) {
        std::cerr << "Item not found\n";
        return false;
    }

    if (!found && matches.size() == 1) {
        foundItem = matches[0];
        found = true;
    }

    if (!found && matches.size() > 1) {
        std::cerr << "Multiple matches found:\n";
        for (size_t i = 0; i < matches.size(); ++i) {
            std::cerr << (i + 1) << ") "
                      << matches[i].id.substr(0, 8) << "  "
                      << matches[i].trashed_at << "  "
                      << matches[i].original_path << "\n";
        }
        std::cerr << "Select number to restore: ";
        std::string input;
        if (!std::getline(std::cin, input)) {
            return false;
        }
        size_t choice = 0;
        try {
            choice = static_cast<size_t>(std::stoul(input));
        } catch (...) {
            std::cerr << "Invalid choice\n";
            return false;
        }
        if (choice < 1 || choice > matches.size()) {
            std::cerr << "Invalid choice\n";
            return false;
        }
        foundItem = matches[choice - 1];
        found = true;
    }

    fs::path targetPath(foundItem.original_path);
    if (fs::exists(targetPath)) {
        std::cerr << "Target already exists: " << targetPath << "\n";
        return false;
    }

    fs::create_directories(targetPath.parent_path());

    fs::path trashDir = trashRoot / foundItem.id;
    fs::path sourcePath = trashDir / fs::path(foundItem.original_path).filename();

    try {
        fs::rename(sourcePath, targetPath);
    } catch (...) {
        if (fs::is_directory(sourcePath)) {
            fs::copy(sourcePath, targetPath,
                     fs::copy_options::recursive |
                     fs::copy_options::copy_symlinks);
        } else {
            fs::copy(sourcePath, targetPath,
                     fs::copy_options::copy_symlinks);
        }
        fs::remove_all(sourcePath);
    }

    // Restore permissions (best effort).
    if (!foundItem.permissions_str.empty()) {
        try {
            auto perms_value = static_cast<fs::perms>(
                std::stoul(foundItem.permissions_str, nullptr, 8));
            fs::permissions(targetPath, perms_value);
        } catch (...) {
        }
    }

    // Restore owner/group only when running as root.
    if (geteuid() == 0) {
        try {
            ::chown(targetPath.c_str(), foundItem.uid, foundItem.gid);
        } catch (...) {
        }
    }

    fs::remove_all(trashDir);
    return true;
}

bool TrashManager::purge(int days) {
    auto trashRoot = getTrashRoot();
    if (!fs::exists(trashRoot)) {
        return true;
    }

    auto now = std::chrono::system_clock::now();
    auto cutoff = now - std::chrono::hours(24 * days);

    for (const auto& entry : fs::directory_iterator(trashRoot)) {
        if (!entry.is_directory()) continue;

        try {
            auto metaPath = entry.path() / "meta.txt";
            if (!fs::exists(metaPath)) continue;

            TrashItem item = readMeta(entry.path());

            if (days < 0) {
                fs::remove_all(entry.path());
            } else {
                std::tm tm = {};
                std::istringstream ss(item.trashed_at);
                ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
                if (!ss.fail()) {
                    auto t = std::chrono::system_clock::from_time_t(timegm(&tm));
                    if (t < cutoff) {
                        fs::remove_all(entry.path());
                    }
                }
            }
        } catch (...) {
            continue;
        }
    }

    return true;
}
