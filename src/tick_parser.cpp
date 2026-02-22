#include "lob/tick_parser.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>

namespace lob {

size_t TickParser::parseFile(const std::string& filepath, EventCallback cb) const {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("TickParser: cannot open file: " + filepath);
    }

    std::string line;
    size_t count = 0;
    size_t line_num = 0;

    // skip header
    if (std::getline(file, line)) {
        ++line_num;
    }

    while (std::getline(file, line)) {
        ++line_num;
        if (line.empty()) continue;

        TickEvent event{};
        if (parseLine(line, event)) {
            cb(event);
            ++count;
        } else {
            std::cerr << "TickParser: skipping malformed line " << line_num
                      << ": " << line << "\n";
        }
    }

    return count;
}

bool TickParser::parseLine(const std::string& line, TickEvent& out) const {
    std::vector<std::string> tokens;
    std::istringstream ss(line);
    std::string token;

    while (std::getline(ss, token, ',')) {
        size_t start = token.find_first_not_of(" \t\r\n");
        size_t end   = token.find_last_not_of(" \t\r\n");
        if (start == std::string::npos) {
            tokens.emplace_back("");
        } else {
            tokens.push_back(token.substr(start, end - start + 1));
        }
    }

    if (tokens.size() < 6) return false;

    try {
        int c_ts   = columns_[0];
        int c_type = columns_[1];
        int c_id   = columns_[2];
        int c_side = columns_[3];
        int c_px   = columns_[4];
        int c_qty  = columns_[5];

        if (static_cast<size_t>(std::max({c_ts, c_type, c_id, c_side, c_px, c_qty}))
            >= tokens.size()) {
            return false;
        }

        out.timestamp = std::stoull(tokens[c_ts]);

        const auto& type_str = tokens[c_type];
        if (type_str == "1" || type_str == "LIMIT" || type_str == "limit") {
            out.type = OrderType::LIMIT;
        } else if (type_str == "2" || type_str == "MARKET" || type_str == "market") {
            out.type = OrderType::MARKET;
        } else if (type_str == "3" || type_str == "CANCEL" || type_str == "cancel") {
            out.type = OrderType::CANCEL;
        } else if (type_str == "4" || type_str == "MODIFY" || type_str == "modify") {
            out.type = OrderType::MODIFY;
        } else {
            out.type = OrderType::LIMIT;
        }

        out.id = std::stoull(tokens[c_id]);

        const auto& side_str = tokens[c_side];
        if (side_str == "1" || side_str == "BUY" || side_str == "buy" || side_str == "B") {
            out.side = Side::BID;
        } else {
            out.side = Side::ASK;
        }

        double raw_price = std::stod(tokens[c_px]);
        out.price = static_cast<Price>(raw_price * price_mult_);

        out.quantity = std::stoll(tokens[c_qty]);

        return true;

    } catch (const std::exception&) {
        return false;
    }
}

} // namespace lob
