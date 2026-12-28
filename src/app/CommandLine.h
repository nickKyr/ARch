#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "app/AppConfig.h"

// What the user asked for on the command line. All options are read before anything runs,
// so their order does not matter (`--calibrate --camera 1` calibrates camera 1).
struct CommandLine {
    enum class Action { Run, Calibrate, MakeMarker, MakeBoard };

    Action action = Action::Run;
    AppConfig config;
    bool debug = false;
    int markerToMake = 0;   // --make-marker [ID]
};

extern const char* const kUsage;

// Parsed command line, or nothing with `error` set (bad value, unknown argument, two actions)
std::optional<CommandLine> parseCommandLine(int argc, const char* const argv[], std::string& error);

// Whole string must be a base-10 int: "abc", "1x" and "" are rejected (std::stoi would throw or accept "1x")
std::optional<int> parseInt(std::string_view s);
