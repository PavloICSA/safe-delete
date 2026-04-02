#ifndef TYPES_H
#define TYPES_H

#include <filesystem>
#include <string>

struct TrashItem {
    std::string id;
    std::string original_path;
    std::string trashed_at;
    std::uintmax_t size_bytes;
    std::string permissions_str;
    uid_t uid;
    gid_t gid;
    bool is_symlink;
    std::string symlink_target;
};

#endif