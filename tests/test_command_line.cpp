#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "app/CommandLine.h"

namespace {

// Parses {"ARch", args...}
std::optional<CommandLine> parse(std::vector<const char*> args, std::string& error) {
    args.insert(args.begin(), "ARch");
    return parseCommandLine(static_cast<int>(args.size()), args.data(), error);
}

}   // namespace

TEST_CASE("No arguments runs the app with the defaults") {
    std::string error;
    const auto cl = parse({}, error);
    REQUIRE(cl);
    CHECK(cl->action == CommandLine::Action::Run);
    CHECK(cl->config.cameraIndex == 0);
    CHECK(cl->config.anchorId == 0);
    CHECK_FALSE(cl->debug);
}

TEST_CASE("Options are applied whatever their order relative to the action") {
    std::string error;
    const auto cl = parse({"--calibrate", "--camera", "1", "--calib", "my.yaml"}, error);
    REQUIRE(cl);
    CHECK(cl->action == CommandLine::Action::Calibrate);
    CHECK(cl->config.cameraIndex == 1);
    CHECK(cl->config.calibrationFile == "my.yaml");
}

TEST_CASE("Option values are parsed") {
    std::string error;
    const auto cl = parse({"--debug", "--marker", "3", "--depth", "edges", "--no-occlusion"}, error);
    REQUIRE(cl);
    CHECK(cl->debug);
    CHECK(cl->config.anchorId == 3);
    CHECK(cl->config.depthMethod == DepthEstimator::Method::EdgeBased);
    CHECK_FALSE(cl->config.occlusionEnabled);
}

TEST_CASE("The --make-marker option takes an optional ID") {
    std::string error;
    auto cl = parse({"--make-marker"}, error);
    REQUIRE(cl);
    CHECK(cl->action == CommandLine::Action::MakeMarker);
    CHECK(cl->markerToMake == 0);

    cl = parse({"--make-marker", "7"}, error);
    REQUIRE(cl);
    CHECK(cl->markerToMake == 7);
}

TEST_CASE("Bad values are rejected with a message instead of a crash") {
    std::string error;
    CHECK_FALSE(parse({"--camera", "abc"}, error));
    CHECK(error.find("--camera") != std::string::npos);
    CHECK_FALSE(parse({"--marker", "250"}, error));
    CHECK_FALSE(parse({"--make-marker", "1x"}, error));
    CHECK_FALSE(parse({"--depth", "edge"}, error));
    CHECK(error.find("edge") != std::string::npos);
}

TEST_CASE("Unknown arguments and two actions are rejected") {
    std::string error;
    CHECK_FALSE(parse({"--frobnicate"}, error));
    CHECK(error.find("--frobnicate") != std::string::npos);
    CHECK_FALSE(parse({"--calibrate", "--make-board"}, error));
}

TEST_CASE("parseInt accepts only whole integers") {
    CHECK(parseInt("12") == 12);
    CHECK(parseInt("-3") == -3);
    CHECK_FALSE(parseInt(""));
    CHECK_FALSE(parseInt("1x"));
    CHECK_FALSE(parseInt("99999999999"));   // overflow
}
