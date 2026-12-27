#pragma once
// What people type in the editor: words to search for, sums in number fields and colors.
#include <optional>
#include <span>
#include <string>
#include <string_view>
namespace engine {
// How well text answers a search: higher is better, none is not at all. The letters of each word stand in this order in text, but others
// can be between them. The words can come in any order. Long searches can also have one or two letters too many. Empty: 0 for each text.
std::optional<int> searchScore(std::string_view query, std::string_view text);
int searchCut(std::span<const int> scores); // Of all answers to a search: the ones below this are not worth showing.
// Numbers with + - * / % ** ( ) PI and TAU. None: this is not a sum, or it has no result.
std::optional<double> calculate(std::string_view sum);
std::optional<unsigned> readColor(std::string_view text); // 0xrrggbb. A name of the web such as "tomato", #rrggbb or #rgb.
} // namespace engine
