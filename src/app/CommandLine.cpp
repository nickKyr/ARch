#include "app/CommandLine.h"

#include <charconv>

const char* const kUsage =
    "Usage: ARch [--debug] [--camera N] [--marker ID] [--calib FILE] "
    "[--depth learned|edges|gradient|marker] [--no-occlusion]\n"
    "       ARch --calibrate | --make-marker [ID] | --make-board\n";

namespace {

constexpr int kDictionarySize = 250;   // DICT_6X6_250

std::optional<DepthEstimator::Method> parseDepthMethod(const std::string& m) {
    using M = DepthEstimator::Method;
    if (m == "learned") return M::Learned;
    if (m == "edges") return M::EdgeBased;
    if (m == "gradient") return M::VerticalGradient;
    if (m == "marker") return M::MarkerBased;
    return std::nullopt;
}

}   // namespace

std::optional<int> parseInt(std::string_view s) {
    int value = 0;
    const char* end = s.data() + s.size();
    // from_chars gets the end pointer too, so data() need not be null-terminated
    // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage)
    const auto [ptr, ec] = std::from_chars(s.data(), end, value);
    if (ec != std::errc() || ptr != end) return std::nullopt;
    return value;
}

std::optional<CommandLine> parseCommandLine(int argc, const char* const argv[], std::string& error) {
    CommandLine cl;
    AppConfig& config = cl.config;
    bool actionSet = false;

    const auto setAction = [&](CommandLine::Action action) {
        if (actionSet) {
            error = "Use only one of --calibrate, --make-marker and --make-board";
            return false;
        }
        cl.action = action;
        actionSet = true;
        return true;
    };
    const auto markerId = [&](const char* option, const char* value) -> std::optional<int> {
        const auto id = parseInt(value);
        if (!id || *id < 0 || *id >= kDictionarySize) {
            error = std::string(option) + " needs a marker ID from 0 to 249, got '" + value + "'";
            return std::nullopt;
        }
        return id;
    };

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc && argv[i + 1][0] != '-';

        if (arg == "--debug" || arg == "-d") {
            cl.debug = true;
        } else if (arg == "--calib" && hasValue) {
            config.calibrationFile = argv[++i];
        } else if (arg == "--camera" && hasValue) {
            const auto index = parseInt(argv[++i]);
            if (!index || *index < 0) {
                error = std::string("--camera needs a camera index (0, 1, ...), got '") + argv[i] + "'";
                return std::nullopt;
            }
            config.cameraIndex = *index;
        } else if (arg == "--marker" && hasValue) {
            const auto id = markerId("--marker", argv[++i]);
            if (!id) return std::nullopt;
            config.anchorId = *id;
        } else if (arg == "--depth" && hasValue) {
            const auto method = parseDepthMethod(argv[++i]);
            if (!method) {
                error = std::string("Unknown depth method '") + argv[i] +
                        "' (learned, edges, gradient or marker)";
                return std::nullopt;
            }
            config.depthMethod = *method;
        } else if (arg == "--no-occlusion") {
            config.occlusionEnabled = false;
        } else if (arg == "--calibrate") {
            if (!setAction(CommandLine::Action::Calibrate)) return std::nullopt;
        } else if (arg == "--make-marker") {
            if (!setAction(CommandLine::Action::MakeMarker)) return std::nullopt;
            if (hasValue) {
                const auto id = markerId("--make-marker", argv[++i]);
                if (!id) return std::nullopt;
                cl.markerToMake = *id;
            }
        } else if (arg == "--make-board") {
            if (!setAction(CommandLine::Action::MakeBoard)) return std::nullopt;
        } else {
            error = "Unknown argument " + arg;
            return std::nullopt;
        }
    }
    return cl;
}
