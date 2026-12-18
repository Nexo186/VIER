// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"

#include <optional>
#include <string>

namespace vier {

std::string projectToJson(const Project& project);
std::optional<Project> projectFromJson(const std::string& text, std::string* error = nullptr);
// Atomic save: write temp file in same directory then rename over target.
bool saveProjectToFile(const Project& project, const std::string& path, std::string* error = nullptr);
std::optional<Project> loadProjectFromFile(const std::string& path, std::string* error = nullptr);
// Crash recovery: autosave file is "<project>.autosave.json" next to the project
// (or "<path>.autosave.json" for unsaved projects). Returns path if it exists.
std::string autosavePathFor(const std::string& projectPath);
bool saveAutosave(const Project& project, const std::string& projectPath);
std::optional<Project> loadAutosave(const std::string& projectPath, std::string* error = nullptr);
bool atomicWriteFile(const std::string& path, const std::string& content, std::string* error = nullptr);
std::optional<std::string> readWholeFile(const std::string& path);

} // namespace vier
