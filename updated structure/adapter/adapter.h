#ifndef ADAPTER_H
#define ADAPTER_H

#include <deque>
#include <optional>
#include <string>
#include <vector>

struct Record {
    long id = 0;
    std::vector<std::string> lines;
};

class History {
public:
    void add(Record record);
    const Record* find(long id) const;
    long oldest() const;
    long newest() const;

private:
    std::deque<Record> records_;
};

std::optional<Record> make_record(const std::string& frame, std::string& error);
std::vector<std::string> handle_request(const std::string& request, const History& history);

#endif
