#include "scenario_record.h"
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace {

bool parseDouble(const std::string &text, double &value)
{
    char *end = nullptr;
    value = std::strtod(text.c_str(), &end);
    return end != text.c_str() && *end == '\0' && std::isfinite(value);
}

bool parseInt(const std::string &text, int &value)
{
    char *end = nullptr;
    long parsed = std::strtol(text.c_str(), &end, 10);
    value = static_cast<int>(parsed);
    return end != text.c_str() && *end == '\0' && parsed >= 0 && value == parsed;
}

bool validTargetType(const std::string &type)
{
    return type == "PERSONNEL" || type == "LOGISTICS" || type == "APC" || type == "TANK" || type == "RADAR";
}

}

bool ScenarioRecord::fromParts(std::int64_t id, const std::vector<std::string> &parts, ScenarioRecord &record)
{
    if (id <= 0 || parts.size() < 9 ||
        (parts[0] != "hover" && parts[0] != "forward")) {
        return false;
    }

    ScenarioRecord parsed;
    parsed.id = id;
    parsed.model = parts[0];

    std::istringstream altitudeInput(parts[1]);
    std::istringstream windInput(parts[2]);
    int targetCount = 0;

    if (!(altitudeInput >> parsed.altitude) ||
        !std::isfinite(parsed.altitude) || parsed.altitude <= 0.0 ||
        !parseInt(parts[3], targetCount) ||
        targetCount < 1 ||
        !(windInput >> parsed.windX >> parsed.windY) ||
        !std::isfinite(parsed.windX) || !std::isfinite(parsed.windY)) {
        return false;
    }

    const std::size_t expectedSize = static_cast<std::size_t>(4 + targetCount + 5);
    if (parts.size() != expectedSize) {
        return false;
    }

    for (int i = 0; i < targetCount; ++i) {
        const std::string &line = parts[4 + i];
        std::istringstream input(line);
        ScenarioTarget target;

        if (!(input >> target.x >> target.y >> target.hp >> target.type) ||
            !std::isfinite(target.x) || !std::isfinite(target.y) ||
            !std::isfinite(target.hp) || target.hp < 1.0 ||
            !validTargetType(target.type)) {
            return false;
        }
        parsed.targets.push_back(std::move(target));
    }

    std::istringstream impact(parts[4 + targetCount]);
    std::istringstream release(parts[5 + targetCount]);
    std::istringstream summary(parts[7 + targetCount]);

    if (!(impact >> parsed.impactX >> parsed.impactY) ||
        !(release >> parsed.releaseX >> parsed.releaseY) ||
        !(summary >> parsed.destroyed >> parsed.valueSum >> parsed.weaponPrice >> parsed.net) ||
        !std::isfinite(parsed.impactX) || !std::isfinite(parsed.impactY) ||
        !std::isfinite(parsed.releaseX) || !std::isfinite(parsed.releaseY)) {
        return false;
    }

    parsed.weapon = parts[6 + targetCount];
    if (parsed.weapon.empty() ||
        !parseDouble(parts[8 + targetCount], parsed.radius) ||
        parsed.radius < 0.0) {
        return false;
    }

    record = std::move(parsed);
    return true;
}
