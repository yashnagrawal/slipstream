#include "codec.h"
#include <charconv>

std::int64_t parse_price(std::string_view text) {
    auto dot = text.find('.');
    std::string_view whole = text. substr(0, dot);
    
}