#include "kernel/SymbolTable.h"
#include <algorithm>

void SymbolTable::setVariable(const std::string& name, int value) {
    std::lock_guard<std::mutex> lock(mtx_);
    uint16_t clamped = static_cast<uint16_t>(std::clamp(value, 0, 65535));
    if (table_.find(name) == table_.end() && table_.size() >= MAX_VARIABLES) {
        return;
    }
    table_[name] = clamped;
}

uint16_t SymbolTable::getVariable(const std::string& name) {
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = table_.find(name);
    if (it == table_.end()) {
        if (table_.size() < MAX_VARIABLES) {
            table_[name] = 0;
            return 0;
        }
        return 0;
    }
    return it->second;
}

bool SymbolTable::hasVariable(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mtx_);
    return table_.find(name) != table_.end();
}

bool SymbolTable::isFull() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return table_.size() >= MAX_VARIABLES;
}

size_t SymbolTable::variableCount() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return table_.size();
}

std::vector<std::pair<std::string, uint16_t>> SymbolTable::snapshot() const {
    std::lock_guard<std::mutex> lock(mtx_);
    std::vector<std::pair<std::string, uint16_t>> result;
    result.reserve(table_.size());
    for (const auto& pair : table_) {
        result.push_back(pair);
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    return result;
}
