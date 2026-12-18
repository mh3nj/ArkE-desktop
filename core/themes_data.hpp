#pragma once
#include <vector>
#include "types.hpp"

namespace arke {

inline const char* DEFAULT_THEME_ID = "anar-dark";

inline const std::vector<ThemeConfig>& mh3njPresets() {
  static const std::vector<ThemeConfig> presets = {
    ThemeConfig{"anar-dark", "Anar Dark", "Anar", "dark", "#43262b", "#3d2227", "#f2e8e9", "#b19196", "#ef8093", "#1d1113", false, false},
    ThemeConfig{"anar-light", "Anar Light", "Anar", "light", "#eed9dd", "#eaced3", "#17080a", "#885d64", "#c0203b", "#d0939d", false, false},
    ThemeConfig{"baran-dark", "Baran Dark", "Baran", "dark", "#2e343b", "#292f36", "#eaedef", "#9aa0a8", "#8bbde4", "#14171a", false, false},
    ThemeConfig{"baran-light", "Baran Light", "Baran", "light", "#dfe3e9", "#d6dbe2", "#0c0f13", "#68717d", "#2f79b1", "#a3b0c0", false, false},
    ThemeConfig{"ember-dark", "Ember Dark", "Ember", "dark", "#372c27", "#332924", "#f2ebe8", "#b09b92", "#d38a73", "#1d1714", false, false},
    ThemeConfig{"ember-light", "Ember Light", "Ember", "light", "#ede8e5", "#e9e2df", "#170c08", "#876a5e", "#994329", "#cfc0ba", false, false},
    ThemeConfig{"firouzeh-dark", "Firouzeh Dark", "Firouzeh", "dark", "#284141", "#243b3b", "#e8f2f2", "#93afaf", "#ef9180", "#111d1d", false, false},
    ThemeConfig{"firouzeh-light", "Firouzeh Light", "Firouzeh", "light", "#daeeed", "#d0e8e8", "#081716", "#5f8685", "#c03820", "#95cecd", false, false},
    ThemeConfig{"harbor-dark", "Harbor Dark", "Harbor", "dark", "#28323a", "#252f36", "#e8eef2", "#92a3b0", "#7fb9d2", "#14191d", false, false},
    ThemeConfig{"harbor-light", "Harbor Light", "Harbor", "light", "#e5e9ec", "#dfe3e7", "#081017", "#5e7687", "#2c6f8c", "#bac3cb", false, false},
    ThemeConfig{"heather-dark", "Heather Dark", "Heather", "dark", "#352836", "#312531", "#f1e8f2", "#ae92b0", "#c28bd0", "#19131a", false, false},
    ThemeConfig{"heather-light", "Heather Light", "Heather", "light", "#ebe6eb", "#e6dfe6", "#160817", "#855e87", "#813993", "#c9bbc9", false, false},
    ThemeConfig{"kahroba-dark", "Kahroba Dark", "Kahroba", "dark", "#423627", "#3c3123", "#f2eee8", "#b0a392", "#ecbe83", "#1d1811", false, false},
    ThemeConfig{"kahroba-light", "Kahroba Light", "Kahroba", "light", "#eee5da", "#e9decf", "#171008", "#87755e", "#bc7a24", "#cfb594", false, false},
    ThemeConfig{"linen-dark", "Linen Dark", "Linen", "dark", "#383227", "#342e24", "#f2eee8", "#b0a592", "#d8a579", "#1d1a14", false, false},
    ThemeConfig{"linen-light", "Linen Light", "Linen", "light", "#efece7", "#ebe7e0", "#171108", "#87785e", "#995d29", "#d4ccbf", false, false},
    ThemeConfig{"moss-dark", "Moss Dark", "Moss", "dark", "#2a3627", "#273224", "#eaf2e8", "#98b092", "#7dca8c", "#141a13", false, false},
    ThemeConfig{"moss-light", "Moss Light", "Moss", "light", "#e3e9e2", "#dde3db", "#0b1708", "#66875e", "#2c773b", "#b8c6b5", false, false},
    ThemeConfig{"nilofar-dark", "Nilofar Dark", "Nilofar", "dark", "#293d40", "#25373a", "#e9f0f1", "#94aaae", "#86d4e9", "#121b1c", false, false},
    ThemeConfig{"nilofar-light", "Nilofar Light", "Nilofar", "light", "#dceaec", "#d1e4e7", "#091416", "#617f84", "#2899b8", "#98c3cb", false, false},
    ThemeConfig{"quartz-dark", "Quartz Dark", "Quartz", "dark", "#2d2f34", "#292b30", "#e8ebf2", "#929cb0", "#91a3d4", "#151618", false, false},
    ThemeConfig{"quartz-light", "Quartz Light", "Quartz", "light", "#e7e8e9", "#e0e1e3", "#080d17", "#5e6c87", "#375095", "#bdbfc3", false, false},
    ThemeConfig{"sepehr-dark", "Sepehr Dark", "Sepehr", "dark", "#272c42", "#23283c", "#e8eaf2", "#9298b0", "#8398ec", "#11131d", false, false},
    ThemeConfig{"sepehr-light", "Sepehr Light", "Sepehr", "light", "#dadeee", "#cfd4e9", "#080b17", "#5e6687", "#2442bc", "#94a0cf", false, false},
    ThemeConfig{"setareh-dark", "Setareh Dark", "Setareh", "dark", "#2c2a35", "#27262f", "#e6e5eb", "#9795a3", "#a69dd2", "#111014", false, false},
    ThemeConfig{"setareh-light", "Setareh Light", "Setareh", "light", "#e1e0e8", "#d8d7e1", "#0d0c13", "#6d6a7b", "#574a96", "#a9a5be", false, false},
    ThemeConfig{"simorgh-dark", "Simorgh Dark", "Simorgh", "dark", "#32233c", "#2d1f36", "#e9e1ee", "#9f8cac", "#efbf80", "#130d17", false, false},
    ThemeConfig{"simorgh-light", "Simorgh Light", "Simorgh", "light", "#e6daee", "#dfcfe9", "#110817", "#775e87", "#c07b20", "#b794cf", false, false},
    ThemeConfig{"yasi-dark", "Yasi Dark", "Yasi", "dark", "#2a2742", "#26233c", "#e9e8f2", "#9592b0", "#9383ec", "#12111d", false, false},
    ThemeConfig{"yasi-light", "Yasi Light", "Yasi", "light", "#dcdaee", "#d2cfe9", "#0a0817", "#635e87", "#3b24bc", "#9b94cf", false, false},
    ThemeConfig{"zafaran-dark", "Zafaran Dark", "Zafaran", "dark", "#423a27", "#3c3523", "#f2efe8", "#b0a892", "#efc880", "#1d1a11", false, false},
    ThemeConfig{"zafaran-light", "Zafaran Light", "Zafaran", "light", "#f1ede1", "#ece6d6", "#1f190b", "#8d8162", "#c08820", "#d2c39b", false, false},
    ThemeConfig{"zeytoon-dark", "Zeytoon Dark", "Zeytoon", "dark", "#323f2a", "#2e3a26", "#ecf1e9", "#9fad95", "#a8e788", "#161c12", false, false},
    ThemeConfig{"zeytoon-light", "Zeytoon Light", "Zeytoon", "light", "#e2ecdc", "#dae6d2", "#0e1609", "#6f8362", "#59b42c", "#adc99a", false, false},
  };
  return presets;
}

} // namespace arke
