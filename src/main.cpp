#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numeric>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

struct Unit {
    std::string name;
    std::int64_t usage_milli{};
    std::int64_t cents{};
    std::int64_t remainder{};
};

std::vector<std::string> parse_csv_row(std::string_view line) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quoted && c == '"' && i + 1 < line.size() && line[i + 1] == '"') {
            field += '"'; ++i;
        } else if (c == '"') {
            quoted = !quoted;
        } else if (c == ',' && !quoted) {
            fields.push_back(field); field.clear();
        } else {
            field += c;
        }
    }
    if (quoted) throw std::runtime_error("unterminated quoted CSV field");
    fields.push_back(field);
    return fields;
}

std::int64_t parse_milli(std::string_view value) {
    const auto dot = value.find('.');
    const auto whole_text = value.substr(0, dot);
    std::int64_t whole{};
    auto [ptr, ec] = std::from_chars(whole_text.data(), whole_text.data() + whole_text.size(), whole);
    if (ec != std::errc{} || ptr != whole_text.data() + whole_text.size() || whole < 0)
        throw std::runtime_error("invalid non-negative meter reading: " + std::string(value));
    std::int64_t fraction = 0;
    if (dot != std::string_view::npos) {
        auto part = value.substr(dot + 1);
        if (part.empty() || part.size() > 3) throw std::runtime_error("readings support up to 3 decimals");
        for (char c : part) {
            if (c < '0' || c > '9') throw std::runtime_error("invalid meter reading");
            fraction = fraction * 10 + (c - '0');
        }
        for (std::size_t i = part.size(); i < 3; ++i) fraction *= 10;
    }
    return whole * 1000 + fraction;
}

std::int64_t parse_cents(std::string_view value) {
    const auto dot = value.find('.');
    const auto whole_text = value.substr(0, dot);
    std::int64_t whole{};
    auto [ptr, ec] = std::from_chars(whole_text.data(), whole_text.data() + whole_text.size(), whole);
    if (ec != std::errc{} || ptr != whole_text.data() + whole_text.size() || whole < 0)
        throw std::runtime_error("bill total must be a non-negative amount");
    int fraction = 0;
    if (dot != std::string_view::npos) {
        const auto part = value.substr(dot + 1);
        if (part.empty() || part.size() > 2) throw std::runtime_error("bill total supports up to 2 decimals");
        for (char c : part) {
            if (c < '0' || c > '9') throw std::runtime_error("invalid bill total");
            fraction = fraction * 10 + (c - '0');
        }
        if (part.size() == 1) fraction *= 10;
    }
    return whole * 100 + fraction;
}

std::string csv_escape(const std::string& value) {
    if (value.find_first_of(",\"\n") == std::string::npos) return value;
    std::string out = "\"";
    for (char c : value) { if (c == '"') out += '"'; out += c; }
    return out + "\"";
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::runtime_error("usage: sharedmeter <readings.csv> <bill-total>");
        std::ifstream file(argv[1]);
        if (!file) throw std::runtime_error("could not open readings CSV");
        const auto total_cents = parse_cents(argv[2]);
        std::string line;
        if (!std::getline(file, line)) throw std::runtime_error("readings CSV is empty");
        if (parse_csv_row(line) != std::vector<std::string>{"unit", "previous", "current"})
            throw std::runtime_error("header must be unit,previous,current");

        std::vector<Unit> units;
        while (std::getline(file, line)) {
            if (line.empty()) continue;
            auto fields = parse_csv_row(line);
            if (fields.size() != 3) throw std::runtime_error("each row needs exactly 3 columns");
            if (fields[0].empty()) throw std::runtime_error("unit name cannot be empty");
            const auto previous = parse_milli(fields[1]);
            const auto current = parse_milli(fields[2]);
            if (current < previous) throw std::runtime_error("current reading is below previous for " + fields[0]);
            if (std::any_of(units.begin(), units.end(), [&](const Unit& u) { return u.name == fields[0]; }))
                throw std::runtime_error("duplicate unit name: " + fields[0]);
            units.push_back({fields[0], current - previous, 0, 0});
        }
        if (units.empty()) throw std::runtime_error("at least one reading row is required");
        const auto total_usage = std::accumulate(units.begin(), units.end(), std::int64_t{0},
            [](std::int64_t sum, const Unit& u) { return sum + u.usage_milli; });
        if (total_usage == 0 && total_cents != 0) throw std::runtime_error("cannot allocate a non-zero bill across zero usage");

        std::int64_t allocated = 0;
        for (auto& unit : units) {
            if (total_usage == 0) continue;
            const auto numerator = total_cents * unit.usage_milli;
            unit.cents = numerator / total_usage;
            unit.remainder = numerator % total_usage;
            allocated += unit.cents;
        }
        std::vector<std::size_t> order(units.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            if (units[a].remainder != units[b].remainder) return units[a].remainder > units[b].remainder;
            return units[a].name < units[b].name;
        });
        for (std::int64_t i = 0; i < total_cents - allocated; ++i)
            ++units[order[static_cast<std::size_t>(i) % order.size()]].cents;

        std::cout << "unit,usage,bill_share\n";
        for (const auto& unit : units) {
            std::cout << csv_escape(unit.name) << ',' << unit.usage_milli / 1000 << '.';
            const auto fraction = unit.usage_milli % 1000;
            std::cout << (fraction < 100 ? "0" : "") << (fraction < 10 ? "0" : "") << fraction << ','
                      << unit.cents / 100 << '.';
            const auto cents = unit.cents % 100;
            if (cents < 10) std::cout << '0';
            std::cout << cents << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "sharedmeter: " << error.what() << '\n';
        return 2;
    }
}
