#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include "trash_manager.h"

using namespace std;
using namespace std::filesystem;

// Small helper: keep prompts consistent and friendly.
static bool confirm_trash(const std::string& path_str) {
    std::cout << "trash '" << path_str << "'? (y/n) ";
    std::cout.flush();
    std::string answer;
    if (!std::getline(std::cin, answer)) {
        return false;
    }
    return !answer.empty() && (answer[0] == 'y' || answer[0] == 'Y');
}

int main(int argc, char* argv[]) {
    // If no args, show the simplest usage and exit early.
    if (argc < 2) {
        cerr << "Usage: safe-rm <file>\n";
        cerr << "       safe-list\n";
        cerr << "       safe-restore <id>\n";
        cerr << "       safe-purge [days]\n";
        return 1;
    }

    // Quick help shortcut, so users aren’t forced to guess.
    if (argc >= 2) {
        string first = argv[1];
        if (first == "--help" || first == "-h") {
            cerr << "Usage: safe-rm <file>\n";
            cerr << "       safe-list\n";
            cerr << "       safe-restore <id>\n";
            cerr << "       safe-purge [days]\n";
            return 0;
        }
    }

    string cmd = argv[1];

    // Flags are global: we scan once and reuse for both modes.
    bool interactive = false;
    bool recursive = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-i") interactive = true;
        if (arg == "-r") recursive = true;
    }

    // Subcommand mode: safe-rm <files...>
    if (cmd == "safe-rm") {
        if (argc < 3) {
            cerr << "Usage: safe-rm <file>\n";
            return 1;
        }

        int exit_code = 0;

        for (int i = 2; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "-i" || arg == "-r") {
                continue;
            }

            path p(argv[i]);
            if (is_directory(p) && !recursive) {
                cerr << "Is a directory (use -r): " << p << "\n";
                exit_code = 1;
                continue;
            }
            if (!exists(p)) {
                cerr << "File not found: " << p << "\n";
                exit_code = 1;
                continue;
            }
            if (interactive && !confirm_trash(p.string())) {
                exit_code = 2;
                continue;
            }

            // Core action: move to trash and report the ID.
            string uuid = TrashManager::moveToTrash(p);
            if (uuid.empty()) {
                exit_code = 1;
                continue;
            }

            cout << "Moved to trash: " << uuid << "\n";
        }

        return exit_code;
    }

    // List mode: shows what’s currently in the trash.
    if (cmd == "safe-list") {
        auto items = TrashManager::listTrash();
        cout << "ID              Date                Orig Path\n";
        for (const auto& item : items) {
            cout << item.id.substr(0, 8) << "      " << item.trashed_at
                 << "    " << item.size_bytes << "    " << item.original_path << "\n";
        }
        return 0;
    }

    // Restore mode: accepts ID or a substring and restores safely.
    if (cmd == "safe-restore") {
        if (argc < 3) {
            cerr << "Usage: safe-restore <id>\n";
            return 1;
        }
        string query = argv[2];
        bool success = TrashManager::restoreItem(query);
        if (!success) {
            return 1;
        }
        cout << "Restored successfully\n";
        return 0;
    }

    // Purge mode: respects days, and asks before deleting everything.
    if (cmd == "safe-purge") {
        int days = -1;
        if (argc >= 3) {
            try {
                days = std::stoi(argv[2]);
            } catch (...) {
                std::cerr << "Invalid days value\n";
                return 1;
            }
        }

        if (days < 0) {
            std::cout << "Purge all trash items? (y/n) ";
            std::cout.flush();
            std::string answer;
            if (!std::getline(std::cin, answer) || answer.empty() ||
                (answer[0] != 'y' && answer[0] != 'Y')) {
                std::cout << "Aborted\n";
                return 2;
            }
        }

        bool success = TrashManager::purge(days);
        if (!success) {
            return 1;
        }
        std::cout << "Purged successfully\n";
        return 0;
    }

    // Default mode: treat argv[1..] as paths (so safe-rm works like rm).
    bool is_command =
        (cmd == "safe-rm" || cmd == "safe-list" || cmd == "safe-restore" || cmd == "safe-purge");

    if (!is_command) {
        int exit_code = 0;

        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "-i" || arg == "-r") {
                continue;
            }

            path p(argv[i]);
            if (is_directory(p) && !recursive) {
                cerr << "Is a directory (use -r): " << p << "\n";
                exit_code = 1;
                continue;
            }
            if (interactive && !confirm_trash(p.string())) {
                exit_code = 2;
                continue;
            }
            string uuid = TrashManager::moveToTrash(p);
            if (uuid.empty()) {
                exit_code = 1;
                continue;
            }

            cout << "Moved to trash: " << uuid << "\n";
        }

        return exit_code;
    }

    // If we got here, the command is unknown.
    cerr << "Unknown command: " << cmd << "\n";
    cerr << "Usage: safe-rm <file>\n";
    cerr << "       safe-list\n";
    cerr << "       safe-restore <id>\n";
    cerr << "       safe-purge [days]\n";
    return 1;
}
