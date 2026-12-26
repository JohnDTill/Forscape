from collections import OrderedDict
from ctypes import c_uint8
import json
from math import ceil, log2
import os
from pathlib import Path
import re


def get_definition():
    with open('settings_definition.json', encoding='utf-8') as settings_def_file:
        settings_def = json.load(settings_def_file)
        return settings_def
    

def varupper(val):
    return re.sub(r'\W+', '', val.strip().replace(' ', '_')).upper()


def vartitle(val):
    return re.sub(r'\W+', '', val.title())


def hash(word, a):
    hash = c_uint8(len(word))
    for char in word[:2]:
        hash.value ^= c_uint8(ord(char)).value
        hash.value *= a

    for char in word[-1:-2:-1]:
        hash.value ^= c_uint8(ord(char)).value
        hash.value *= a

    return hash


def hash_str(a):
    return (
        "static constexpr size_t MIN_HASH_LENGTH = 2;\n"
        "\n"
        "uint8_t hash(std::string_view str) noexcept {\n"
        "    assert(str.size() >= 2);\n"
        "    const uint8_t hash = ((((\n"
        f"        (str.size() ^ static_cast<uint8_t>(str[0]))*{a})\n"
        f"        ^ static_cast<uint8_t>(str[1]))*{a})\n"
        f"        ^ static_cast<uint8_t>(str.back()))*{a};\n"
        # "    uint8_t hash = str.size();\n"
        # "    for(char ch : str){\n"
        # "        hash ^= static_cast<uint8_t>(ch);\n"
        # f"        hash *= {a};\n"
        # "    }\n"
        "    \n"
        "    return hash;\n"
        "}\n"
    )


def build_perfect_hash(keys):
    for a in range(256):
        if len({hash(key, a).value for key in keys}) == len(keys):
            return lambda key: hash(key, a).value, hash_str(a)
    raise Exception("Failed to find perfect hash")

def main():
    inputs = [
        Path("settings_definition.json"),
        Path("codegen.py"),
    ]

    outputs = [
        Path("../src/forscape_settings.cpp"),
        Path("../include/forscape_settings.h"),
        Path("../src/forscape_settings_diff.cpp"),
        Path("../include/forscape_settings_diff.h"),
        Path("../src/forscape_settings_diff_dialog.ui")
    ]

    if all([path.is_file() for path in outputs]) and max([os.path.getmtime(path) for path in inputs]) < min([os.path.getmtime(path) for path in outputs]):
        print("Skipping settings code generation since outputs are more recent than source files")
        return

    settings_def = get_definition()
    options = OrderedDict(sorted(settings_def["options"].items()))
    settings = OrderedDict(sorted(settings_def["compiler_settings"].items()))
    errors = []

    for idx, option in enumerate(options):
        options[option]["index"] = idx

    num_settings_bits = ceil(log2(len(settings)))
    num_options_bits = ceil(log2(len(options)))
    setting_typedef = "uint8_t" if num_settings_bits <= 8 else "uint16_t"
    options_typedef = "uint8_t" if num_options_bits <= 8 else "uint16_t"

    settings_header = (
        "#ifndef FORSCAPE_SETTINGS_H\n"
        "#define FORSCAPE_SETTINGS_H\n"
        "\n"
        "#include <array>\n"
        "#include <stddef.h>\n"
        "#include <stdint.h>\n"
        "#include <vector>\n"
        "\n"
        "namespace Forscape {\n"
        "\n"
        "struct ScopedSettings;\n"
        "struct SettingsDiff;\n"
        "struct SettingsDiffView;\n"
        "\n"
        f"typedef {options_typedef} SettingsOption;\n"
        "\n"
    )

    settings_src = (
        "#include \"forscape_settings.h\"\n"
        "\n"
        "#include <cassert>\n"
        "#include \"forscape_settings_diff.h\"\n"
        "\n"
        "namespace Forscape {\n"
        "\n"
    )

    diff_header = (
        "#ifndef FORSCAPE_SETTINGS_DIFF_H\n"
        "#define FORSCAPE_SETTINGS_DIFF_H\n"
        "\n"
        "#include <optional>\n"
        "#include <stdint.h>\n"
        "#include <string>\n"
        "#include <string_view>\n"
        "#include <vector>\n"
        "\n"
        "namespace Forscape {\n"
        "\n"
        "struct Settings;\n"
        "struct ScopedSettings;\n"
        "struct SettingsDiff;\n"
        "class SettingsDiffDialog;\n"
        "\n"
        "/// Immutable view of a diff to update settings\n"
        "struct SettingsDiffView {\n"
        "    /// Interpret a buffer as a SettingsDiffView.\n"
        "    /// This allows for reading a SettingsDiffView from a parse node.\n"
        "    static SettingsDiffView fromBuffer(const size_t* buffer) noexcept;\n"
        "\n"
        "private:\n"
        f"    typedef {setting_typedef} SettingsId;\n"
        f"    typedef {options_typedef} SettingsOption;\n"
        "\n"
        "    size_t num_settings;\n"
        "    const std::pair<SettingsId, SettingsOption>* settings;\n"
        "\n"
        "    friend Settings;\n"
        "    friend ScopedSettings;\n"
        "    friend SettingsDiff;\n"
        "};\n"
        "\n"
        "/// Specifications to override a subset of settings\n"
        "struct SettingsDiff {\n"
        "    /// Append a serialised representation of the SettingsDiff to a string.\n"
        "    void writeString(std::string& out) const;\n"
        "\n"
        "    /// Determine if a string is a valid serialised representation of a SettingsDiff.\n"
        "    static bool isValidSerial(std::string_view str) noexcept;\n"
        "\n"
        "    /// Deserialise a SettingsDiff from a string, writing errors for any invalidly specified settings.\n"
        "    static SettingsDiff fromString(std::string_view str, std::string* error_out = nullptr);\n"
        "\n"
        "    /// Get a view of the diff.\n"
        "    /// This is invalidated when the diff changes.\n"
        "    SettingsDiffView view() const noexcept;\n"
        "\n"
        "    operator SettingsDiffView() const noexcept;\n"
        "\n"
        "    bool operator==(const SettingsDiff& other) const noexcept;\n"
        "\n"
        "    bool empty() const noexcept;\n"
        "\n"
        "    /// Write the diff to a buffer, which can be interpreted as a SettingsDiffView.\n"
        "    /// This allows for copying the diff to a parse node.\n"
        "    void writeToBuffer(std::vector<size_t>& buffer) const;\n"
        "\n"
        "protected:\n"
        f"    typedef {setting_typedef} SettingsId;\n"
        f"    typedef {options_typedef} SettingsOption;\n"
        "    std::vector<std::pair<SettingsId, SettingsOption>> updates;\n"
        "\n"
        "    /// Rather than cache all the inherited settings, set this to build a chain\n"
        "    /// that can be traversed to discover the inherited settings.\n" 
        "    SettingsDiff* prev = nullptr;\n"
        "\n"
        "    friend ScopedSettings;\n"
        "    friend SettingsDiffDialog;\n"
        "};\n"
        "\n"
        "}  // namespace Forscape\n"
        "\n"
        "#endif // FORSCAPE_SETTINGS_DIFF_H\n"
    )

    diff_src = (
        "#include \"forscape_settings_diff.h\"\n" \
        "\n"
        "#include <algorithm>\n"
        "#include <array>\n"
        "#include <cassert>\n"
        "#include <cstring>\n"
        "#include <string_view>\n"
        "\n"
        "namespace Forscape {\n"
        "\n"
    )

    # Write compiler settings enums
    for compiler_setting, compiler_setting_vals in settings.items():
        settings_header += (
            f"/// {compiler_setting_vals['brief']}.\n"
            f"enum class {vartitle(compiler_setting)}Option : SettingsOption {{\n"
        )
        for option in compiler_setting_vals["options"]:
            settings_header += f"    {varupper(option)} = {options[option]['index']},"
            if option in options:
                settings_header += f"  ///< {options[option]['description']}"
            else:
                errors += f"Option {option} was not found (from setting {compiler_setting})"
            settings_header += "\n"
        settings_header += "};\n\n"

    # Write compiler SettingId enum
    settings_header += (
        "/// Enumeration of all alterable compiler settings\n"
        "enum SettingId {\n"
    )
    for compiler_setting, compiler_setting_vals in settings.items():
        settings_header += f"    {(vartitle(compiler_setting)+',').ljust(30)}  ///< {compiler_setting_vals['brief']}\n"
    settings_header += "};\n\n"

    # Write compiler settings struct
    settings_header += (
        "/// Compiler options which change the evaluation of Forscape code and IDE interactions\n"
        "struct Settings {\n"
        "    /// Get default settings before any user overrides\n"
        "    static const Settings& getDefaults() noexcept;\n"
        "\n"
        "    /// Mutate the settings in place with a diff\n"
        "    void applyDiff(const SettingsDiffView& diff) noexcept;\n"
        "\n"
        "    /// Return if the active option is to warn\n"
        "    bool isBehaviourWarn(SettingId id) const noexcept;\n"
        "\n"
        "    /// Return if the active option is to report an error\n"
        "    bool isBehaviourErr(SettingId id) const noexcept;\n"
        "\n"
    )
    for compiler_setting, compiler_setting_vals in settings.items():
        settings_header += (
            f"    /// {compiler_setting_vals['brief']}.\n"
            f"    {vartitle(compiler_setting)}Option get{vartitle(compiler_setting)}Option() const noexcept;\n"
            "\n"
        )
    settings_header += (
        "private:\n"
        "    friend ScopedSettings;\n"
        f"    typedef {setting_typedef} SettingsId;\n"
        f"    std::array<SettingsId, {len(settings)}> compiler_settings;\n"
        f"    static const Settings DEFAULT_SETTINGS;\n"
        f"    Settings(const std::array<SettingsId, {len(settings)}>& compiler_settings) noexcept;\n"
        "};\n"
        "\n"
    )

    settings_header += (
        "/// Locally-scoped compiler options which change the evaluation of Forscape code and IDE interactions\n"
        "struct ScopedSettings {\n"
        "    /// Mutate the settings in place with a diff\n"
        "    void applyDiff(const SettingsDiffView& diff);\n"
        "\n"
        "    /// Perform necessary bookkeeping when entering a new scope\n"
        "    void enterScope();\n"
        "\n"
        "    /// Revert any setting updates made in the scope\n"
        "    void leaveScope() noexcept;\n"
        "\n"
        "    /// Link up diffs\n"
        "    void link(SettingsDiff& diff) noexcept;\n"
        "\n"
        "    /// Reset settings, scope tracking, and internal state\n"
        "    void reset() noexcept;\n"
        "\n"
        "    /// Return if the active option is to warn\n"
        "    bool isBehaviourWarn(SettingId id) const noexcept;\n"
        "\n"
        "    /// Return if the active option is to report an error\n"
        "    bool isBehaviourErr(SettingId id) const noexcept;\n"
        "\n"
    )
    for compiler_setting, compiler_setting_vals in settings.items():
        settings_header += (
            f"    /// {compiler_setting_vals['brief']}.\n"
            f"    {vartitle(compiler_setting)}Option get{vartitle(compiler_setting)}Option() const noexcept;\n"
            "\n"
        )
    settings_header += (
        "    const Settings& getSettings() const noexcept;\n"
        "\n"
        "    operator const Settings&() const noexcept;\n"
        "\n"
        "    #ifndef NDEBUG\n"
        "    /// Return true if `enterScope()` has been called more times than `leaveScope()`\n"
        "    bool isScopeNested() const noexcept;\n"
        "    #endif\n"
        "\n"
        "private:\n"
        f"    typedef {setting_typedef} SettingsId;\n"
        "\n"
        "    Settings settings = Settings::getDefaults();\n"
        "    std::vector<size_t> num_settings_modified_per_scope;\n"
        "    std::vector<std::pair<SettingsId, SettingsOption>> modified_settings;\n"
        "\n"
        "    std::vector<SettingsDiff*> last_diff_per_scope = { nullptr };\n"
        "};\n"
        "\n"
    )

    # Write defaults
    settings_src += (
        f"Settings::Settings(const std::array<SettingsId, {len(settings)}>& compiler_settings) noexcept\n"
        "    : compiler_settings(compiler_settings) {}\n"
        "\n"
        "const Settings Settings::DEFAULT_SETTINGS {{\n"
    )
    for compiler_setting, compiler_setting_vals in settings.items():
        if compiler_setting_vals["default"] in compiler_setting_vals["options"]:
            settings_src += f"        static_cast<SettingsOption>({vartitle(compiler_setting)}Option::{varupper(compiler_setting_vals['default'])}),\n"
        else:
            errors += f"Default {compiler_setting_vals['default']} is not an option of {compiler_setting}"
    settings_src += (
        "}};\n"
        "\n"
        "const Settings& Settings::getDefaults() noexcept { return DEFAULT_SETTINGS; }\n"
        "\n"
        "void Settings::applyDiff(const SettingsDiffView& diff) noexcept {\n"
        "    for(size_t i = diff.num_settings; i-->0;){\n"
        "        const auto [setting_id, setting_value] = diff.settings[i];\n"
        "        compiler_settings[setting_id] = setting_value;\n"
        "    }\n"
        "}\n"
        "\n"
        "bool Settings::isBehaviourWarn(SettingId id) const noexcept {\n"
        "    #ifndef NDEBUG\n"
        f"    static constexpr std::array<bool, {len(settings)}> doesSettingHaveWarningOption {{\n"
    )
    for setting, settings_vals in settings.items():
        settings_src += f"        {'true, ' if 'warn' in settings_vals['options'] else 'false,'}  // {vartitle(setting)}\n"
    settings_src += (
        "    };\n"
        "    #endif\n"
        "\n"
    )

    settings_src += (
        "    assert(id < doesSettingHaveWarningOption.size());\n"
        "    assert(doesSettingHaveWarningOption[id]);\n"
        "\n"
        f"    return compiler_settings[id] == {options['warn']['index']};\n"
        "}\n"
        "\n"
        "bool Settings::isBehaviourErr(SettingId id) const noexcept {\n"
        "    #ifndef NDEBUG\n"
        f"    static constexpr std::array<bool, {len(settings)}> doesSettingHaveErrorOption {{\n"
    )
    for setting, settings_vals in settings.items():
        settings_src += f"        {'true, ' if 'error' in settings_vals['options'] else 'false,'}  // {vartitle(setting)}\n"
    settings_src += (
        "    };\n"
        "    #endif\n"
        "\n"
    )

    settings_src += (
        "    assert(id < doesSettingHaveErrorOption.size());\n"
        "    assert(doesSettingHaveErrorOption[id]);\n"
        "\n"
        f"    return compiler_settings[id] == {options['error']['index']};\n"
        "}\n"
        "\n"
    )

    # Write getter functions
    for idx, (compiler_setting, compiler_setting_vals) in enumerate(settings.items()):
        settings_src += (
            f"{vartitle(compiler_setting)}Option Settings::get{vartitle(compiler_setting)}Option() const noexcept {{\n"
            f"    return static_cast<{vartitle(compiler_setting)}Option>(compiler_settings[{idx}]);\n"
            "}\n\n"
        )

    settings_src += (
        "void ScopedSettings::applyDiff(const SettingsDiffView& diff) {\n"
        "    for(size_t i = diff.num_settings; i-->0;){\n"
        "        const auto [setting_id, setting_value] = diff.settings[i];\n"
        "        modified_settings.push_back({setting_id, settings.compiler_settings[setting_id]});\n"
        "        settings.compiler_settings[setting_id] = setting_value;\n"
        "    }\n"
        "}\n"
        "\n"
        "void ScopedSettings::enterScope() {\n"
        "    num_settings_modified_per_scope.push_back(modified_settings.size());\n"
        "    last_diff_per_scope.push_back(last_diff_per_scope.back());\n"
        "}\n"
        "\n"
        "void ScopedSettings::link(SettingsDiff& diff) noexcept {\n"
        "    diff.prev = last_diff_per_scope.back();\n"
        "    last_diff_per_scope.back() = &diff;\n"
        "}\n"
        "\n"
        "void ScopedSettings::reset() noexcept {\n"
        "    settings = Settings::getDefaults();\n"
        "\n"
        "    modified_settings.clear();\n"
        "    assert(!isScopeNested());\n"
        "    assert(num_settings_modified_per_scope.empty());\n"
        "\n"
        "    last_diff_per_scope.clear();\n"
        "    last_diff_per_scope.push_back(nullptr);\n"
        "}\n"
        "\n"
        "bool ScopedSettings::isBehaviourWarn(SettingId id) const noexcept {\n"
        "    return settings.isBehaviourWarn(id);\n"
        "}\n"
        "\n"
        "bool ScopedSettings::isBehaviourErr(SettingId id) const noexcept {\n"
        "    return settings.isBehaviourErr(id);\n"
        "}\n"
        "\n"
        "void ScopedSettings::leaveScope() noexcept {\n"
        "    assert(isScopeNested());\n"
        "    const size_t num_settings_modified = num_settings_modified_per_scope.back();\n"
        "    num_settings_modified_per_scope.pop_back();\n"
        "    for(size_t i = modified_settings.size(); i --> num_settings_modified;){\n"
        "        const auto [setting_id, setting_value] = modified_settings[i];\n"
        "        settings.compiler_settings[setting_id] = setting_value;\n"
        "    }\n"
        "    modified_settings.resize(num_settings_modified);\n"
        "\n"
        "    last_diff_per_scope.pop_back();\n"
        "}\n"
        "\n"
        "const Settings& ScopedSettings::getSettings() const noexcept {\n"
        "    return settings;\n"
        "}\n"
        "\n"
        "ScopedSettings::operator const Settings&() const noexcept {\n"
        "    return getSettings();\n"
        "}\n"
        "\n"
    )
    for idx, (compiler_setting, compiler_setting_vals) in enumerate(settings.items()):
        settings_src += (
            f"{vartitle(compiler_setting)}Option ScopedSettings::get{vartitle(compiler_setting)}Option() const noexcept {{\n"
            f"    return settings.get{vartitle(compiler_setting)}Option();\n"
            "}\n\n"
        )
    settings_src += (
        "#ifndef NDEBUG\n"
        "bool ScopedSettings::isScopeNested() const noexcept {\n"
        "    return !num_settings_modified_per_scope.empty();\n"
        "}\n"
        "#endif\n"
        "\n"
    )

    # Write diff serialisation
    diff_src += (
        f"typedef {setting_typedef} SettingsId;\n"
        f"typedef {options_typedef} SettingsOption;\n"
        "\n"
        f"static constexpr std::array<std::string_view, {len(settings)}> setting_str {{\n"
    )
    for setting in settings:
        diff_src += f"    \"{vartitle(setting)}\",\n"
    diff_src += (
        "};\n"
        "\n"
        f"static constexpr std::array<std::string_view, {len(options)}> option_str {{\n"
    )
    for option in options:
        diff_src += f"    \"{vartitle(option)}\",\n"
    diff_src += (
        "};\n"
        "\n"
        "void SettingsDiff::writeString(std::string& out) const {\n"
        "    bool subsequent = false;\n"
        "    for(const auto [setting_id, setting_value] : updates){\n"
        "        if(subsequent) out += ',';\n"
        "        subsequent = true;\n"
        "\n"
        "        out += setting_str[setting_id];\n"
        "        out += '=';\n"
        "        out += option_str[setting_value];\n"
        "    }\n"
        "}\n"
        "\n"
    )

    # Write diff deserialisation
    keys = []
    for compiler_setting, compiler_setting_vals in settings.items():
        for option in compiler_setting_vals["options"]:
            key = f"{vartitle(compiler_setting)}={vartitle(option)}"
            keys.append(key)

    hash_fn, hash_str = build_perfect_hash(keys)
    diff_src += hash_str + "\n"

    perfect_hash = dict()
    for setting_id, (compiler_setting, compiler_setting_vals) in enumerate(settings.items()):
        for option in compiler_setting_vals["options"]:
            key = f"{vartitle(compiler_setting)}={vartitle(option)}"
            perfect_hash[hash_fn(key)] = {"key": key, "pair": f"std::make_pair({setting_id},{options[option]['index']})"}

    diff_src += (
        "/// Combine SettingId and SettingsOption to use only 1 dictionary lookup\n"
        "static constexpr std::array<std::string_view, 255> decoding_str_map {\n"
    )
    for i in range(255):
        diff_src += f"    \"{perfect_hash[i]['key'] if i in perfect_hash else ''}\",\n"
    diff_src += "};\n\n"

    diff_src += (
        "static bool isValidSettingOptionPair(std::string_view str) noexcept {\n"
        "    if(str.size() < MIN_HASH_LENGTH) return false;\n"
        "    const uint8_t index = hash(str);\n"
        "    const std::string_view lookup = decoding_str_map[index];\n"
        "    return !lookup.empty() && lookup == str;\n"
        "}\n"
        "\n"
    )

    diff_src += "static constexpr std::array<std::pair<SettingsId, SettingsOption>, 255> decoding_pair {\n"
    for i in range(255):
        diff_src += f"    {perfect_hash[i]['pair'] if i in perfect_hash else 'std::make_pair(0,0)'},\n"
    diff_src += "};\n\n"

    diff_src += (
        "static const std::optional<std::pair<SettingsId, SettingsOption>> getSettingOptionPair(std::string_view str) noexcept {\n"
        "    if(str.size() < MIN_HASH_LENGTH) return std::nullopt;\n"
        "    const uint8_t index = hash(str);\n"
        "    const std::string_view lookup = decoding_str_map[index];\n"
        "    const bool is_valid =  !lookup.empty() && lookup == str;\n"
        "\n"
        "    return is_valid ? std::make_optional(decoding_pair[index]) : std::nullopt;\n"
        "}\n"
        "\n"
        "bool SettingsDiff::isValidSerial(std::string_view str) noexcept {\n"
        "    size_t tail = str.size();\n"
        "    size_t index = tail-1;\n"
        "    for(;;) {\n"
        "        if(index == 0){\n"
        "            return isValidSettingOptionPair(str.substr(index, tail-index));\n"
        "        }else if(str[index] == ','){\n"
        "            if(!isValidSettingOptionPair(str.substr(index+1, tail-(index+1)))) return false;\n"
        "            tail = index;\n"
        "        }\n"
        "\n"
        "        index--;\n"
        "    }\n"
        "}\n"
        "\n"
    )

    diff_src += (
        "SettingsDiff SettingsDiff::fromString(std::string_view str, std::string* error_out){\n"
        "    SettingsDiff diff;\n"
        "\n"
        "    size_t index = 0;\n"
        "    while(index < str.size()){\n"
        "        const size_t start = index;\n"
        "        while(index < str.size() && str[index] != ',') index++;\n"
        "        const std::string_view setting_pair = str.substr(start, index-start);\n"
        "        if(const std::optional<std::pair<SettingsId, SettingsOption>> lookup = getSettingOptionPair(setting_pair)){\n"
        "            diff.updates.push_back( lookup.value() );\n"
        "        }else if(error_out){\n"
        "            if(!error_out->empty()) *error_out += '\\n';\n"
        "            const auto equal_index = setting_pair.find('=');\n"
        "            if(equal_index == std::string_view::npos){\n"
        "                *error_out += \"Missing '=' in \\\"\";\n"
        "                *error_out += setting_pair;\n"
        "            }else if(std::find(setting_str.cbegin(), setting_str.cend(), setting_pair.substr(0, equal_index)) == setting_str.cend()){\n"
        "                *error_out += \"Unknown setting: \\\"\";\n"
        "                *error_out += setting_pair.substr(0, equal_index);\n"
        "            }else if(std::find(option_str.cbegin(), option_str.cend(), setting_pair.substr(equal_index+1)) == option_str.cend()){\n"
        "                *error_out += \"Unknown option: \\\"\";\n"
        "                *error_out += setting_pair.substr(equal_index+1);\n"
        "            }else{\n"
        "                *error_out += \"Invalid option \\\"\";\n"
        "                *error_out += setting_pair.substr(equal_index+1);\n"
        "                *error_out += \"\\\" for setting \\\"\";\n"
        "                *error_out += setting_pair.substr(0, equal_index);\n"
        "            }\n"
        "            *error_out += '\"';\n"
        "        }\n"
        "        index++;\n"
        "    }\n"
        "\n"
        "    return diff;\n"
        "}\n"
        "\n"
    )

    diff_src += (
        "SettingsDiffView SettingsDiff::view() const noexcept {\n"
        "    SettingsDiffView v;\n"
        "    v.num_settings = updates.size();\n"
        "    v.settings = updates.data();\n"
        "    return v;\n"
        "}\n"
        "\n"
        "SettingsDiff::operator SettingsDiffView() const noexcept {\n"
        "    return view();\n"
        "}\n"
        "\n"
        "bool SettingsDiff::operator==(const SettingsDiff& other) const noexcept {\n"
        "    return updates == other.updates;\n"
        "}\n"
        "\n"
        "bool SettingsDiff::empty() const noexcept {\n"
        "    return updates.empty();\n"
        "}\n"
        "\n"
    )

    diff_src += (
        "void SettingsDiff::writeToBuffer(std::vector<size_t>& buffer) const {\n"
        "    const size_t start = buffer.size();\n"
        "    const size_t num_setting_updates = updates.size();\n"
        "    const size_t num_setting_bytes = num_setting_updates * sizeof(std::pair<SettingsId, SettingsOption>);\n"
        "    const size_t num_setting_words = num_setting_bytes / sizeof(size_t) + (num_setting_bytes % sizeof(size_t) != 0);\n"
        "    buffer.resize(start + 1 + num_setting_words);\n"
        "    buffer[start] = num_setting_updates;\n"
        "    if(num_setting_bytes) std::memcpy(&buffer[start+1], updates.data(), num_setting_bytes);\n"
        "}\n"
        "\n"
    )

    diff_src += (
        "SettingsDiffView SettingsDiffView::fromBuffer(const size_t* buffer) noexcept {\n"
        "    SettingsDiffView v;\n"
        "    v.num_settings = *buffer;\n"
        "    v.settings = reinterpret_cast<const std::pair<SettingsId, SettingsOption>*>(buffer+1);\n"
        "    return v;\n"
        "}\n"
        "\n"
    )

    settings_header += (
        "}  // namespace Forscape\n"
        "\n"
        "#endif  // #ifndef FORSCAPE_SETTINGS_H\n"
    )

    if len(errors) != 0:
        msg = "#error The codegen process had errors\n"
        for error in errors:
            msg += error + "\n"
        settings_header = msg + '\n' + settings_header

    settings_src += (
        "}  // namespace Forscape\n"
    )

    diff_src += (
        "}  // namespace Forscape\n"
    )

    os.makedirs(os.path.dirname("../src/forscape_settings.cpp"), exist_ok=True)
    with open(f"../src/forscape_settings.cpp", "w", encoding="utf-8") as settings_src_file:
        settings_src_file.write(settings_src)

    os.makedirs(os.path.dirname("../include/forscape_settings.h"), exist_ok=True)
    with open(f"../include/forscape_settings.h", "w", encoding="utf-8") as settings_header_file:
        settings_header_file.write(settings_header)

    with open(f"../include/forscape_settings_diff.h", "w", encoding="utf-8") as diff_header_file:
        diff_header_file.write(diff_header)

    with open(f"../src/forscape_settings_diff.cpp", "w", encoding="utf-8") as diff_src_file:
        diff_src_file.write(diff_src)

    if len(errors) != 0:
        raise Exception(f"Codegen had errors: {errors}")


if __name__ == "__main__":
    main()
