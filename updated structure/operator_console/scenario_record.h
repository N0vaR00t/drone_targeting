#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct ScenarioTarget {
    std::string type;
    double x = 0.0;
    double y = 0.0;
    double hp = 0.0;
};

struct ScenarioRecord {
    std::int64_t id = 0;
    std::string model;
    double altitude = 0.0;
    double windX = 0.0;
    double windY = 0.0;
    double impactX = 0.0;
    double impactY = 0.0;
    double releaseX = 0.0;
    double releaseY = 0.0;
    std::string weapon;
    double radius = 0.0;
    int destroyed = 0;
    int valueSum = 0;
    int weaponPrice = 0;
    int net = 0;
    std::vector<ScenarioTarget> targets;

    static bool fromParts(std::int64_t id, const std::vector<std::string> &parts, ScenarioRecord &record);
};
