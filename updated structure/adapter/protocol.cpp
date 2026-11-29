#include "adapter.h"
#include "library.h"
#include <charconv>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>

namespace {

bool parse_long(const std::string& text, long& value) {

    if (text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

std::vector<std::string> split_lines(const std::string& text) {

    std::istringstream input(text);
    std::vector<std::string> lines;
    std::string line;

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

double radius_of(const std::string& weapon) {

    if (weapon == "Frag") return 60.0;
    if (weapon == "HE") return 35.0;
    if (weapon == "HEAT") return 15.0;
    return 0.0;
}

}  

void History::add(Record record) {

    if (records_.size() == 16) records_.pop_front();
    records_.push_back(std::move(record));
}

const Record* History::find(long id) const {

    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (it->id == id) return &*it;
    }
    return nullptr;
}

long History::oldest() const {

    return records_.empty() ? 0 : records_.front().id;
}

long History::newest() const {

    return records_.empty() ? 0 : records_.back().id;
}

std::optional<Record> make_record(const std::string& frame, std::string& error) {

    const std::size_t eol = frame.find('\n');
    std::istringstream header(frame.substr(0, eol));
    std::string tag, model, extra;
    Record record;

    if (eol == std::string::npos || !(header >> tag >> record.id >> model) || (header >> extra) || tag != "SCENARIO" || record.id <= 0 || (model != "hover" && model != "forward")) {
        error = "bad frame header";
        return std::nullopt;
    }

    const TrajectoryType trajectory = model == "hover" ? TrajectoryType::Hover : TrajectoryType::Forward;
    const std::string text = frame.substr(eol + 1);
    std::istringstream input(text);
    Scenario scenario{};

    if (parseScenario(input, scenario) != ScenarioParseError::None) {

        error = "bad scenario";
        return std::nullopt;
    }
    input >> std::ws;

    if (!input.eof()) {

        error = "trailing scenario data";
        return std::nullopt;
    }

    const CalculationResult solution = calculate(scenario, trajectory);
    const std::vector<std::string> scene = split_lines(text);
    const std::size_t scene_lines = 3 + scenario.targets.size();

    if (scene.size() != scene_lines) {

        error = "bad scenario lines";
        return std::nullopt;
    }

    record.lines.push_back(model);
    record.lines.insert(record.lines.end(), scene.begin(), scene.begin() + scene_lines);
    std::ostringstream result;

    if (!writeResult(result, solution)) {

        error = "could not format result";
        return std::nullopt;
    }

    result << std::fixed << std::setprecision(2) << radius_of(solution.weapon_name) << '\n';
    for (const std::string& line : split_lines(result.str())) record.lines.push_back(line);
    return record;
}

std::vector<std::string> handle_request(const std::string& request, const History& history) {

    std::istringstream in(request);
    std::string cmd, id_text, part_text, extra;
    in >> cmd >> id_text >> part_text >> extra;

    if (cmd == "STATUS" && id_text.empty()) {
        return {"STATE " + std::to_string(history.oldest()) + ' ' + std::to_string(history.newest())};
    }

    long id = 0, part = 0;

    if (cmd != "GET" || !extra.empty() || !parse_long(id_text, id) || !parse_long(part_text, part)) {
        return {}; 
    }

    const Record* record = history.find(id);

    if (!record) {
        const bool expired = history.oldest() != 0 && id < history.oldest();
        return {"ERR " + id_text + (expired ? " EXPIRED" : " UNKNOWN")};
    }

    const long total = static_cast<long>(record->lines.size());
    if (part < -1 || part >= total) return {};

    std::vector<std::string> responses;
    const long first = part == -1 ? 0 : part;
    const long last = part == -1 ? total : part + 1;

    for (long index = first; index < last; ++index) {

        responses.push_back("DATA " + std::to_string(id) + ' ' + std::to_string(index) + ' ' + std::to_string(total) + ' ' + record->lines[static_cast<std::size_t>(index)]);
    }
    return responses;
}