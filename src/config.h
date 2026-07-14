#pragma once
#include "pch.h"
#include <unordered_map>
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>
#include <cctype>
#include <vector>

namespace Config
{
    // ── Event map ─────────────────────────────────────────────────────────────
    static std::unordered_map<DWORD, std::string> g_eventMap;
    static std::unordered_map<DWORD, std::string> g_eventComments;
    static std::string g_unknown = "Unknown Event";
    static std::string g_uninitialized = "NFSHPR EventID Overlay by Enthuse";
    static std::string g_noComment = "N/A";
    static FILETIME g_eventsLastModified = {};
    static FILETIME g_settingsLastModified = {};

    // ── Keybind ───────────────────────────────────────────────────────────────
    struct Keybind
    {
        bool ctrl  = false;
        bool alt   = false;
        bool shift = false;
        int  vkey  = 'O';
    };
    static Keybind g_toggleBind;

    // ── Overlay settings ───────────────────────────────────────────────────────
    enum class OverlayPosition
    {
        TOP_LEFT,
        TOP_RIGHT,
        BOTTOM_LEFT,
        BOTTOM_RIGHT
    };

    struct OverlaySettings
    {
        OverlayPosition position = OverlayPosition::TOP_LEFT;
        float fontSize = 20.0f;
    };
    static OverlaySettings g_overlaySettings;

    // ─────────────────────────────────────────────────────────────────────────
    // Helpers
    // ─────────────────────────────────────────────────────────────────────────
    static std::string Trim(const std::string& s)
    {
        size_t a = s.find_first_not_of(" \t\r\n");
        size_t b = s.find_last_not_of(" \t\r\n");
        return (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
    }

    static std::string ToUpper(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), ::toupper);
        return s;
    }

    // Parse "AA BB CC DD" → DWORD little-endian
    static bool ParseHexID(const std::string& hex, DWORD& out)
    {
        std::istringstream ss(hex);
        std::string tok;
        uint8_t bytes[4] = {};
        int n = 0;
        while (ss >> tok && n < 4)
        {
            try { bytes[n++] = (uint8_t)std::stoul(tok, nullptr, 16); }
            catch (...) { return false; }
        }
        if (n != 4) return false;
        out = (DWORD)bytes[0]
            | ((DWORD)bytes[1] << 8)
            | ((DWORD)bytes[2] << 16)
            | ((DWORD)bytes[3] << 24);
        return true;
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Minimal JSON parser for:  [ { "ID": "...", "Name": "..." }, ... ]
    // No external dependencies.
    // ─────────────────────────────────────────────────────────────────────────
    static std::string JsonExtractString(const std::string& src, size_t& pos)
    {
        if (pos >= src.size() || src[pos] != '"') return {};
        ++pos;
        std::string result;
        while (pos < src.size() && src[pos] != '"')
        {
            if (src[pos] == '\\') ++pos;
            if (pos < src.size()) result += src[pos++];
        }
        if (pos < src.size()) ++pos;
        return result;
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Hot-reload helpers
    // ─────────────────────────────────────────────────────────────────────────
    static FILETIME GetFileModificationTime(const std::string& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA fileAttr;
        FILETIME result = {};
        if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fileAttr))
            result = fileAttr.ftLastWriteTime;
        return result;
    }

    static bool FilesEqual(const FILETIME& a, const FILETIME& b)
    {
        return a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime;
    }

    inline void LoadEvents(const std::string& path)
    {
        g_eventMap.clear();
        g_eventComments.clear();

        std::ifstream file(path);
        if (!file.is_open()) return;

        std::string src((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());

        size_t pos = 0;
        auto skip = [&]() {
            while (pos < src.size() &&
                   (src[pos] == ' ' || src[pos] == '\t' ||
                    src[pos] == '\r' || src[pos] == '\n')) ++pos;
        };

        while (pos < src.size())
        {
            pos = src.find('{', pos);
            if (pos == std::string::npos) break;
            ++pos;

            std::string id, name, comment;

            for (int field = 0; field < 5 && pos < src.size(); ++field)
            {
                skip();
                if (pos >= src.size() || src[pos] == '}') break;
                if (src[pos] != '"') { ++pos; continue; }

                std::string key = JsonExtractString(src, pos);
                skip();
                if (pos < src.size() && src[pos] == ':') ++pos;
                skip();
                std::string val = JsonExtractString(src, pos);
                skip();
                if (pos < src.size() && src[pos] == ',') ++pos;

                std::string keyUp = ToUpper(key);
                if      (keyUp == "ID")      id      = Trim(val);
                else if (keyUp == "NAME")    name    = val;
                else if (keyUp == "COMMENT") comment = val;
            }

            if (!id.empty() && !name.empty())
            {
                DWORD dw = 0;
                if (ParseHexID(id, dw))
                {
                    g_eventMap[dw] = name;
                    g_eventComments[dw] = comment.empty() ? g_noComment : comment;
                }
            }
        }

        g_eventsLastModified = GetFileModificationTime(path);
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Settings / keybind parser
    // ─────────────────────────────────────────────────────────────────────────
    static int KeyNameToVK(const std::string& name)
    {
        if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z')
            return name[0];

        if (name.size() >= 2 && name[0] == 'F')
        {
            try {
                int n = std::stoi(name.substr(1));
                if (n >= 1 && n <= 12) return VK_F1 + (n - 1);
            } catch (...) {}
        }

        if (name == "INSERT")   return VK_INSERT;
        if (name == "DELETE")   return VK_DELETE;
        if (name == "HOME")     return VK_HOME;
        if (name == "END")      return VK_END;
        if (name == "PAGEUP")   return VK_PRIOR;
        if (name == "PAGEDOWN") return VK_NEXT;

        return 0;
    }

    static OverlayPosition ParseOverlayPosition(const std::string& pos)
    {
        std::string upper = ToUpper(Trim(pos));
        if (upper == "TOP_LEFT" || upper == "TOPLEFT") return OverlayPosition::TOP_LEFT;
        if (upper == "TOP_RIGHT" || upper == "TOPRIGHT") return OverlayPosition::TOP_RIGHT;
        if (upper == "BOTTOM_LEFT" || upper == "BOTTOMLEFT") return OverlayPosition::BOTTOM_LEFT;
        if (upper == "BOTTOM_RIGHT" || upper == "BOTTOMRIGHT") return OverlayPosition::BOTTOM_RIGHT;
        return OverlayPosition::TOP_LEFT;  // default
    }

    static void ParseKeybind(const std::string& value, Keybind& bind)
    {
        bind = {};
        std::string upper = ToUpper(Trim(value));

        std::istringstream ss(upper);
        std::string tok;
        while (std::getline(ss, tok, '+'))
        {
            tok = Trim(tok);
            if      (tok == "CTRL")  bind.ctrl  = true;
            else if (tok == "ALT")   bind.alt   = true;
            else if (tok == "SHIFT") bind.shift = true;
            else
            {
                int vk = KeyNameToVK(tok);
                if (vk) bind.vkey = vk;
            }
        }
    }

    inline void LoadSettings(const std::string& path)
    {
        g_toggleBind = { true, false, false, 'O' }; // default CTRL+O
        g_overlaySettings = { OverlayPosition::TOP_LEFT, 20.0f};  // defaults

        std::ifstream file(path);
        if (!file.is_open()) return;

        std::string line;
        while (std::getline(file, line))
        {
            auto hash = line.find('#');
            if (hash != std::string::npos) line = line.substr(0, hash);
            line = Trim(line);
            if (line.empty()) continue;

            auto colon = line.find(':');
            if (colon == std::string::npos) continue;

            std::string key = ToUpper(Trim(line.substr(0, colon)));
            std::string val = Trim(line.substr(colon + 1));

            if (key == "TOGGLEOVERLAY")
                ParseKeybind(val, g_toggleBind);
            else if (key == "OVERLAYPOSITION")
                g_overlaySettings.position = ParseOverlayPosition(val);
            else if (key == "FONTSIZE")
            {
                try { g_overlaySettings.fontSize = std::stof(val); }
                catch (...) { g_overlaySettings.fontSize = 20.0f; }
            }
        }

        g_settingsLastModified = GetFileModificationTime(path);
    }

    inline void CheckAndReloadEvents(const std::string& path)
    {
        FILETIME currentModTime = GetFileModificationTime(path);
        if (!FilesEqual(currentModTime, g_eventsLastModified))
        {
            LoadEvents(path);
            g_eventsLastModified = currentModTime;
        }
    }

    inline void CheckAndReloadSettings(const std::string& path)
    {
        FILETIME currentModTime = GetFileModificationTime(path);
        if (!FilesEqual(currentModTime, g_settingsLastModified))
        {
            LoadSettings(path);
            g_settingsLastModified = currentModTime;
        }
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Public accessors
    // ─────────────────────────────────────────────────────────────────────────
    inline const std::string& GetEventName(DWORD id)
    {
        if (id == 0) return g_uninitialized;
        auto it = g_eventMap.find(id);
        return (it != g_eventMap.end()) ? it->second : g_unknown;
    }

    inline const std::string& GetEventComment(DWORD id)
    {
        auto it = g_eventComments.find(id);
        return (it != g_eventComments.end()) ? it->second : g_noComment;
    }

    inline const Keybind& GetToggleBind() { return g_toggleBind; }

    inline const OverlaySettings& GetOverlaySettings() { return g_overlaySettings; }
    inline OverlayPosition GetOverlayPosition() { return g_overlaySettings.position; }
    inline float GetFontSize() { return g_overlaySettings.fontSize; }
}
