#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class SymbolTable {
public:
    static constexpr size_t MAX_VARIABLES = 32; // 64 bytes / 2 bytes per uint16_t

    SymbolTable() = default;
    SymbolTable(const SymbolTable&) = delete;
    SymbolTable& operator=(const SymbolTable&) = delete;

    void     setVariable(const std::string& name, int value);
    uint16_t getVariable(const std::string& name);
    bool     hasVariable(const std::string& name) const;
    bool     isFull() const;
    size_t   variableCount() const;

    std::vector<std::pair<std::string, uint16_t>> snapshot() const;

private:
    std::unordered_map<std::string, uint16_t> table_;
    mutable std::mutex                        mtx_;
};
