#pragma once
#include <string_view>

namespace grp::i18n {

enum class Lang { En, Zh };

Lang lang();
void set_lang(Lang l);
bool toggle();
const char* lang_label();

// Exact-match UI translation. Unknown strings are returned unchanged.
std::string_view localize(std::string_view text);
const char* tr(const char* en);

}  // namespace grp::i18n
