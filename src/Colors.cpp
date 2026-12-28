// Colour names from Beat Surgeon by PhoenixBlaze0 (the CSS names plus some chat friendly ones).

#include "Colors.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace Surgeon::Colors {
    static std::unordered_map<std::string_view, uint32_t> const Names{
        {"aliceblue", 0xF0F8FF},
        {"antiquewhite", 0xFAEBD7},
        {"aqua", 0x00FFFF},
        {"aquamarine", 0x7FFFD4},
        {"azure", 0xF0FFFF},
        {"beige", 0xF5F5DC},
        {"bisque", 0xFFE4C4},
        {"black", 0x000000},
        {"blanchedalmond", 0xFFEBCD},
        {"blue", 0x0000FF},
        {"blueviolet", 0x8A2BE2},
        {"brown", 0xA52A2A},
        {"burlywood", 0xDEB887},
        {"cadetblue", 0x5F9EA0},
        {"chartreuse", 0x7FFF00},
        {"chocolate", 0xD2691E},
        {"coral", 0xFF7F50},
        {"cornflowerblue", 0x6495ED},
        {"cornsilk", 0xFFF8DC},
        {"crimson", 0xDC143C},
        {"cyan", 0x00FFFF},
        {"darkblue", 0x00008B},
        {"darkcyan", 0x008B8B},
        {"darkgoldenrod", 0xB8860B},
        {"darkgray", 0xA9A9A9},
        {"darkgrey", 0xA9A9A9},
        {"darkgreen", 0x006400},
        {"darkkhaki", 0xBDB76B},
        {"darkmagenta", 0x8B008B},
        {"darkolivegreen", 0x556B2F},
        {"darkorange", 0xFF8C00},
        {"darkorchid", 0x9932CC},
        {"darkred", 0x8B0000},
        {"darksalmon", 0xE9967A},
        {"darkseagreen", 0x8FBC8F},
        {"darkslateblue", 0x483D8B},
        {"darkslategray", 0x2F4F4F},
        {"darkslategrey", 0x2F4F4F},
        {"darkturquoise", 0x00CED1},
        {"darkviolet", 0x9400D3},
        {"deeppink", 0xFF1493},
        {"deepskyblue", 0x00BFFF},
        {"dimgray", 0x696969},
        {"dimgrey", 0x696969},
        {"dodgerblue", 0x1E90FF},
        {"firebrick", 0xB22222},
        {"floralwhite", 0xFFFAF0},
        {"forestgreen", 0x228B22},
        {"fuchsia", 0xFF00FF},
        {"gainsboro", 0xDCDCDC},
        {"ghostwhite", 0xF8F8FF},
        {"gold", 0xFFD700},
        {"goldenrod", 0xDAA520},
        {"gray", 0x808080},
        {"grey", 0x808080},
        {"green", 0x008000},
        {"greenyellow", 0xADFF2F},
        {"honeydew", 0xF0FFF0},
        {"hotpink", 0xFF69B4},
        {"indianred", 0xCD5C5C},
        {"indigo", 0x4B0082},
        {"ivory", 0xFFFFF0},
        {"khaki", 0xF0E68C},
        {"lavender", 0xE6E6FA},
        {"lavenderblush", 0xFFF0F5},
        {"lawngreen", 0x7CFC00},
        {"lemonchiffon", 0xFFFACD},
        {"lightblue", 0xADD8E6},
        {"lightcoral", 0xF08080},
        {"lightcyan", 0xE0FFFF},
        {"lightgoldenrodyellow", 0xFAFAD2},
        {"lightgray", 0xD3D3D3},
        {"lightgrey", 0xD3D3D3},
        {"lightgreen", 0x90EE90},
        {"lightpink", 0xFFB6C1},
        {"lightsalmon", 0xFFA07A},
        {"lightseagreen", 0x20B2AA},
        {"lightskyblue", 0x87CEFA},
        {"lightslategray", 0x778899},
        {"lightslategrey", 0x778899},
        {"lightsteelblue", 0xB0C4DE},
        {"lightyellow", 0xFFFFE0},
        {"lime", 0x00FF00},
        {"limegreen", 0x32CD32},
        {"linen", 0xFAF0E6},
        {"magenta", 0xFF00FF},
        {"maroon", 0x800000},
        {"mediumaquamarine", 0x66CDAA},
        {"mediumblue", 0x0000CD},
        {"mediumorchid", 0xBA55D3},
        {"mediumpurple", 0x9370DB},
        {"mediumseagreen", 0x3CB371},
        {"mediumslateblue", 0x7B68EE},
        {"mediumspringgreen", 0x00FA9A},
        {"mediumturquoise", 0x48D1CC},
        {"mediumvioletred", 0xC71585},
        {"midnightblue", 0x191970},
        {"mintcream", 0xF5FFFA},
        {"mistyrose", 0xFFE4E1},
        {"moccasin", 0xFFE4B5},
        {"navajowhite", 0xFFDEAD},
        {"navy", 0x000080},
        {"oldlace", 0xFDF5E6},
        {"olive", 0x808000},
        {"olivedrab", 0x6B8E23},
        {"orange", 0xFFA500},
        {"orangered", 0xFF4500},
        {"orchid", 0xDA70D6},
        {"palegoldenrod", 0xEEE8AA},
        {"palegreen", 0x98FB98},
        {"paleturquoise", 0xAFEEEE},
        {"palevioletred", 0xDB7093},
        {"papayawhip", 0xFFEFD5},
        {"peachpuff", 0xFFDAB9},
        {"peru", 0xCD853F},
        {"pink", 0xFFC0CB},
        {"plum", 0xDDA0DD},
        {"powderblue", 0xB0E0E6},
        {"purple", 0x800080},
        {"rebeccapurple", 0x663399},
        {"red", 0xFF0000},
        {"rosybrown", 0xBC8F8F},
        {"royalblue", 0x4169E1},
        {"saddlebrown", 0x8B4513},
        {"salmon", 0xFA8072},
        {"sandybrown", 0xF4A460},
        {"seagreen", 0x2E8B57},
        {"seashell", 0xFFF5EE},
        {"sienna", 0xA0522D},
        {"silver", 0xC0C0C0},
        {"skyblue", 0x87CEEB},
        {"slateblue", 0x6A5ACD},
        {"slategray", 0x708090},
        {"slategrey", 0x708090},
        {"snow", 0xFFFAFA},
        {"springgreen", 0x00FF7F},
        {"steelblue", 0x4682B4},
        {"tan", 0xD2B48C},
        {"teal", 0x008080},
        {"thistle", 0xD8BFD8},
        {"tomato", 0xFF6347},
        {"turquoise", 0x40E0D0},
        {"violet", 0xEE82EE},
        {"wheat", 0xF5DEB3},
        {"white", 0xFFFFFF},
        {"whitesmoke", 0xF5F5F5},
        {"yellow", 0xFFFF00},
        {"yellowgreen", 0x9ACD32},
        {"navyblue", 0x000080},
        {"sky", 0x87CEEB},
        {"blood", 0x8A0303},
        {"bloodred", 0x8A0303},
        {"neonpink", 0xFF10F0},
        {"neongreen", 0x39FF14},
        {"neonblue", 0x1F51FF},
        {"neon", 0x39FF14},
        {"mint", 0x98FF98},
        {"peach", 0xFFDAB9},
        {"rose", 0xFF007F},
        {"lilac", 0xC8A2C8},
        {"mauve", 0xE0B0FF},
        {"burgundy", 0x800020},
        {"wine", 0x722F37},
        {"champagne", 0xF7E7CE},
        {"cream", 0xFFFDD0},
        {"ivorywhite", 0xFFFFF0},
        {"offwhite", 0xFAFAFA},
        {"charcoal", 0x36454F},
        {"graphite", 0x474A51},
        {"amber", 0xFFBF00},
        {"azureblue", 0x007FFF},
        {"cobalt", 0x0047AB},
        {"sapphire", 0x0F52BA},
        {"ruby", 0xE0115F},
        {"emerald", 0x50C878},
        {"jade", 0x00A86B},
        {"turquoiseblue", 0x40E0D0},
        {"tealblue", 0x008080},
        {"ultramarine", 0x3F00FF},
        {"periwinkle", 0xCCCCFF},
        {"seafoam", 0x9FE2BF},
        {"seafoamgreen", 0x9FE2BF},
        {"sunset", 0xFA7268},
        {"sunrise", 0xFFAA33},
        {"ice", 0xD6F0FF},
        {"iceblue", 0xD6F0FF},
        {"frost", 0xE4F0FF},
        {"bubblegum", 0xFF69B4},
        {"cottoncandy", 0xFFBCD9},
        {"lavenderpurple", 0x967BB6},
    };

    static std::optional<uint32_t> Hex(std::string text) {
        if (!text.empty() && text[0] == '#')
            text.erase(0, 1);
        if (text.size() == 3)
            text = {text[0], text[0], text[1], text[1], text[2], text[2]};
        if (text.size() != 6 || !std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isxdigit(c); }))
            return std::nullopt;
        return (uint32_t) std::strtoul(text.c_str(), nullptr, 16);
    }

    std::vector<UnityEngine::Color> Read(std::vector<std::string> const& words, size_t from) {
        std::vector<UnityEngine::Color> found;
        for (size_t at = from; at < words.size() && found.size() < 2;) {
            std::optional<uint32_t> color;
            size_t used = 1;
            // longest name first, so "medium sea green" is not read as something shorter
            for (size_t count = std::min<size_t>(3, words.size() - at); count >= 1 && !color; count--) {
                std::string name;
                for (size_t i = at; i < at + count; i++)
                    for (unsigned char c : words[i])
                        if (c != '-' && c != '_')
                            name += (char) std::tolower(c);
                if (auto known = Names.find(name); known != Names.end()) {
                    color = known->second;
                    used = count;
                }
            }
            if (!color)
                color = Hex(words[at]);
            if (color)
                found.emplace_back(((*color >> 16) & 255) / 255.0f, ((*color >> 8) & 255) / 255.0f, (*color & 255) / 255.0f, 1.0f);
            at += used;
        }
        return found;
    }
}
