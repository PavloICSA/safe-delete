#ifndef TYPES_H
#define TYPES_H

#include <filesystem>
#include <string>

// Single record that describes one trashed item.
struct TrashItem {
    std::string id;              // Unique trash ID
    std::string original_path;   // Where it came from
    std::string trashed_at;      // ISO 8601 time (UTC)
    std::uintmax_t size_bytes;   // File size (0 for directories)
    std::string permissions_str; // Stored as octal string (e.g., 0644)
    uid_t uid;                   // Owner user ID
    gid_t gid;                   // Owner group ID
    bool is_symlink;             // Whether the original was a symlink
    std::string symlink_target;  // Target if it was a symlink
};

#endif
