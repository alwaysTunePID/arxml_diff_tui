#include "nlohmann/json.hpp"
#include <filesystem>
#include <fstream>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace ftxui;

#define DIFF_FILES_DIR "C:/Users/kemil/Code/logs/arxml_diff/"

std::map<std::string, json> LoadAllJsonFiles(const std::string& directory_path)
{
    std::map<std::string, json> result;

    for (const auto& entry : fs::directory_iterator(directory_path)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            const auto& path = entry.path();
            std::ifstream f(path);
            if (!f) {
                std::cerr << "Failed to open: " << path << '\n';
                continue;
            }

            try {
                json data = json::parse(f);
                result[path.filename().string()] = std::move(data);
            } catch (const std::exception& e) {
                std::cerr << "Error parsing " << path << ": " << e.what() << '\n';
            }
        }
    }

    return result;
}

// Define a special style for some menu entry.
MenuEntryOption Colored(ftxui::Color c)
{
    MenuEntryOption option;
    option.transform = [c](EntryState state) {
        state.label = (state.active ? "> " : "  ") + state.label;
        Element e = text(state.label) | color(c);
        if (state.focused)
            e = e | inverted;
        if (state.active)
            e = e | bold;
        return e;
    };
    return option;
}

std::vector<std::string> split(const std::string& str, char delim)
{
    std::vector<std::string> parts;
    std::stringstream ss(str);
    std::string item;
    while (std::getline(ss, item, delim)) {
        if (!item.empty()) {
            parts.push_back(item);
        }
    }
    return parts;
}

std::string format_change_entry(const json& change)
{
    std::string change_type;
    if (change.contains("change_type") && change["change_type"].is_string()) {
        change_type = change["change_type"];
    }

    if (!change.contains("key") || !change["key"].is_object()) {
        return "Invalid change";
    }
    const auto& key = change["key"];

    std::string def_ref, short_name;

    if (key.contains("DEFINITION-REF") && key["DEFINITION-REF"].is_string()) {
        def_ref = key["DEFINITION-REF"];
    }

    if (key.contains("VALUE-REF") && key["VALUE-REF"].is_string()) {
        short_name = key["VALUE-REF"];
    } else if (key.contains("SHORT-NAME") && key["SHORT-NAME"].is_string()) {
        short_name = key["SHORT-NAME"];
    }

    std::vector<std::string> def_parts = split(def_ref, '/');
    std::string def_ref_end = def_parts.empty() ? "" : def_parts.back();

    std::string result;
    if (change_type == "added") {
        result = "+ " + def_ref_end + ": " + short_name;
    } else if (change_type == "removed") {
        result = "- " + def_ref_end + ": " + short_name;
    } else if (change_type == "changed") {
        std::string old_value, new_value;
        if (change.contains("old_value") && change["old_value"].is_string()) {
            old_value = change["old_value"];
        }
        if (change.contains("new_value") && change["new_value"].is_string()) {
            new_value = change["new_value"];
        }
        result = "~ " + def_ref_end + ": " + old_value + " -> " + new_value;
    } else {
        result = "Invalid change type: " + change_type;
    }

    return result;
}

int main()
{
    auto json_files = LoadAllJsonFiles(DIFF_FILES_DIR);

    std::vector<std::string> file_names;
    std::vector<std::pair<std::string, std::string>> all_changes;
    Components menu_entries;

    for (const auto& [filename, data] : json_files) {
        file_names.push_back(filename);

        menu_entries.push_back(Renderer([filename] {
            return text(filename) | center;
        }));
        all_changes.emplace_back(filename, "Title");

        for (const auto& item : data) {
            if (!item.contains("changes") || !item["changes"].is_array())
                continue;

            for (const auto& change : item["changes"]) {
                std::string change_label = format_change_entry(change);

                MenuEntryOption entry_option {};
                if (change.contains("change_type")) {
                    if (change["change_type"] == "removed") {
                        entry_option = Colored(Color::Red);
                    } else if (change["change_type"] == "added") {
                        entry_option = Colored(Color::Green);
                    } else if (change["change_type"] == "changed") {
                        entry_option = Colored(Color::Yellow);
                    } else {
                        entry_option = Colored(Color::Cyan); // Default color for other types
                    }
                }

                auto entry = MenuEntry(change_label, entry_option);
                menu_entries.push_back(entry);
                all_changes.emplace_back(filename, change_label);
            }
        }

        menu_entries.push_back(Renderer([] { return separator(); }));
        all_changes.emplace_back(filename, "Separator");
    }

    auto screen = ScreenInteractive::TerminalOutput();

    int selected = 0;
    auto change_menu = Container::Vertical(
        menu_entries,
        &selected);

    auto file_menu_renderer = Renderer([&] {
        std::vector<Element> rendered_files;
        const std::string& current_file = all_changes[selected].first;

        for (const auto& fname : file_names) {
            Element label = text(fname);
            if (fname == current_file) {
                label = label | bold | color(Color::White) | bgcolor(Color::Blue);
            }
            rendered_files.push_back(label);
        }

        return vbox(std::move(rendered_files)) | size(WIDTH, EQUAL, 40);
    });

    auto root_container = Container::Horizontal({
        change_menu // only interactive component
    });

    auto renderer = Renderer(root_container, [&] {
        return hbox({ file_menu_renderer->Render() | border,
            vbox({
                hbox(text("Selected index = "), text(std::to_string(selected))),
                separator(),
                change_menu->Render() | frame | flex,
            }) | border
                | flex });
    });

    screen.Loop(renderer);

    std::cout << "Selected element = " << selected << std::endl;

    return 0;
}
