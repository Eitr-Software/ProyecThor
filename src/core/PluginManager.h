#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ProyecThor::Core {

struct PluginArgSpec {
    std::string name;         // CLI flag name: --<name>
    std::string label;        // Human-readable label shown in UI
    std::string placeholder;  // Input placeholder text
    std::string defaultValue; // Default value
};

struct PluginAction {
    std::string                id;
    std::string                cliAction;   // Value sent via --action (defaults to id)
    std::string                name;
    std::string                description;
    std::vector<PluginArgSpec> args;
};

struct PluginInfo {
    std::string               id;
    std::string               name;
    std::string               version     = "1.0.0";
    std::string               author      = "Comunidad";
    std::string               description;
    std::string               icon        = "puzzle";  // Logical icon key mapped to Slint SVG
    std::string               accentHex   = "#06b6d4"; // Accent color (#RRGGBB)
    uint8_t                   accentR     = 6;
    uint8_t                   accentG     = 182;
    uint8_t                   accentB     = 212;
    bool                      defaultShowInToolbar = false;
    std::string               runtime;    // Optional explicit interpreter ("python3", "node", "bash", ...)
    std::string               entrypoint; // Relative or absolute script/binary path
    std::string               pluginDir;  // Folder containing the plugin
    std::string               sourceTag;  // "Usuario" | "Incluido" | "Script"
    bool                      isStandaloneScript = false;
    std::vector<PluginAction> actions;
};

struct PluginExecResult {
    bool        success       = false;
    int         exitCode      = -1;
    std::string rawOutput;
    std::string displayOutput;
    std::string errorMessage;

    // Optional host actions parsed from stdout JSON
    bool        hasProjectText = false;
    std::string projectText;
    std::string projectRef;

    bool        hasSendAlert   = false;
    std::string alertText;

    bool        hasPlayUrl     = false;
    std::string playUrl;

    bool        hasSaveSong    = false;
    std::string songTitle;
    std::string songLyrics;

    bool        clearAll       = false;
};

class PluginManager {
public:
    PluginManager() = default;

    // Scans user, executable-adjacent, and local working-dir plugin folders.
    // Deduplicates by plugin id (user plugins take precedence over bundled ones).
    void ScanPlugins();

    const std::vector<PluginInfo>& Plugins() const { return m_Plugins; }
    const PluginInfo* FindById(const std::string& id) const;

    // Directories scanned in priority order (index 0 is always the user writable plugins folder).
    std::vector<std::string> GetSearchPaths() const;
    std::string GetUserPluginsDir() const;

    // Executes an action of `plugin` synchronously (call from worker thread to keep UI responsive).
    static PluginExecResult ExecuteAction(
        const PluginInfo& plugin,
        const PluginAction& action,
        const std::unordered_map<std::string, std::string>& argValues,
        const std::string& appVersion = "1.2.0",
        int timeoutSec = 45
    );

    static bool ParseHexColor(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b);

private:
    bool LoadManifestPlugin(const std::string& dirPath, const std::string& sourceTag, PluginInfo& out) const;
    bool LoadStandaloneScript(const std::string& filePath, const std::string& sourceTag, PluginInfo& out) const;

    std::vector<PluginInfo> m_Plugins;
};

} // namespace ProyecThor::Core
