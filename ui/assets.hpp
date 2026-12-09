#pragma once

#include "ui.hpp"

namespace ui::assets {

struct IconBitmap {
    Icon icon;
    int width;
    int height;
    int top;
    const char* pixels;
    bool toned = false;
};

inline constexpr const char* regularFontFile = "micross.ttf";
inline constexpr const char* boldFontFile = "tahomabd.ttf";
inline constexpr float fontSize = 13.0f;

struct GlyphPatch {
    bool bold;
    char symbol;
    int width;
    int height;
    int top;
    const char* rows;
};

inline constexpr GlyphPatch glyphPatches[] = {
    {false, '\"', 3, 3, -10,
     "# #"
     "# #"
     "# #"},
    {false, '-', 5, 1, -3,
     "#####"},
    {false, '7', 5, 9, -9,
     "#####"
     "    #"
     "   # "
     "   # "
     "  #  "
     "  #  "
     " #   "
     " #   "
     " #   "},
    {false, '=', 5, 4, -5,
     "#####"
     "     "
     "     "
     "#####"},
    {false, 'M', 7, 9, -9,
     "#     #"
     "#     #"
     "##   ##"
     "##   ##"
     "# # # #"
     "# # # #"
     "#  #  #"
     "#  #  #"
     "#     #"},
    {true, 'D', 6, 8, -8,
     "####  "
     "#  ## "
     "#   ##"
     "#   ##"
     "#   ##"
     "#   ##"
     "#  ## "
     "####  "},
    {true, 'F', 4, 8, -8,
     "####"
     "#   "
     "#   "
     "####"
     "#   "
     "#   "
     "#   "
     "#   "},
    {true, 'b', 6, 9, -9,
     "##    "
     "##    "
     "##    "
     "##    "
     "##### "
     "##  ##"
     "##  ##"
     "##  ##"
     "##### "},
    {true, 'g', 6, 7, -5,
     " #####"
     "##  ##"
     "##  ##"
     "##  ##"
     " #####"
     "    ##"
     " #### "},
};

inline constexpr IconBitmap icons[] = {
    {Icon::Toggle, 12, 9, 4,
     "  579888751 "
     " 9fffffffe8 "
     "7ffffff77ee6"
     "dfffff4  3fc"
     "efffff    ee"
     "dfffff6  6fc"
     "6dfffffbaed6"
     " 6eeeedffd6 "
     "  24566642  "},
    {Icon::Sliders, 12, 12, 2,
     "   13       "
     "  2bfb2     "
     "cffd deffefc"
     "467dad766664"
     "   372 35   "
     "3554457dbc53"
     "cfffffe82fed"
     " 322 24dca  "
     "  397  13   "
     "79e8cb888886"
     "aef4adceddda"
     "  7fc2      "},
    {Icon::Dropper, 12, 13, 2,
     "        495 "
     "       6ffe9"
     "     26ffffe"
     "    9bfffffd"
     "    7fffffe3"
     "   377efed4 "
     "  5ec 7fe4  "
     " 4ec 267e4  "
     " ec 3ec     "
     "4f52dd2     "
     "7fded2      "
     "ee982       "
     "42          "},
    {Icon::User, 9, 13, 4,
     "    884  "
     "  4ffff4 "
     "  bffffb "
     "  ffffff "
     "  bfffbb "
     "  4bffb4 "
     "     4   "
     "  488884 "
     " 8ffffff8"
     "8ffffffff"
     "fffffffff"
     "fbfffffff"
     "444444444"},
    {Icon::Globe, 12, 12, 4,
     "     44     "
     "  4b4ff4b8  "
     " 8f88ff88f8 "
     "4ff4bfff4ff4"
     " 44 4444 444"
     "fff4ffff4ffb"
     "fff4ffff4fff"
     "bbf4bfbb fbb"
     " 44 4444 44 "
     " ff4bffb4ff "
     " 4f88ff8bf4 "
     "  4b4ff4b4  "},
    {Icon::Eye, 12, 9, 6,
     "   4bffb4   "
     "  bf8  8fb  "
     " bf bfbb fb "
     "bf 8ff  4 fb"
     "fb bff    bf"
     "bf 4ffb 4 fb"
     " bf 8ff8 fb "
     "  bf8  8fb  "
     "   4bffb4   "},
    {Icon::Music, 12, 12, 4,
     "          44"
     "      48bffb"
     "   48fffffff"
     "   bfffffbff"
     "   fbbfb8 8f"
     "   fb4    8f"
     "   f8     8f"
     "   f8   4bbf"
     "  4b8  4ffff"
     "8fff4  4ffff"
     "ffff8   8b84"
     "8ffb        "},
    {Icon::Bars, 12, 10, 5,
     "          4b"
     "          4f"
     "        b44f"
     "        f44f"
     "     88 f44f"
     "     bb f44f"
     "  4b 8b f44f"
     "  4f 8b f44f"
     "b44f 8b f44f"
     "f44f bb f44f"},
    {Icon::Quote, 12, 9, 6,
     " 4bb    8bb "
     "4ffb   8ffb "
     "bf     fb   "
     "fb84   fb84 "
     "fffff  ffffb"
     "fffff  fffff"
     "fffff  fffff"
     "fffff  ffffb"
     "4bb84  48bb4"},
    {Icon::Plug, 8, 12, 4,
     " 84  48 "
     " b8  8b "
     " f8  8f "
     " 84  48 "
     "bbbbbbbb"
     "bfffffff"
     "bbfffffb"
     "8ffffff8"
     " bffffb "
     " 4bffb4 "
     "   bb   "
     "   8b   "},
    {Icon::Monitor, 11, 11, 4,
     "8ffffffffff"
     "fb444448888"
     "f4        4"
     "f4        4"
     "f4        4"
     "f4        4"
     "fffffffffff"
     "fffffffffff"
     "4bbbbffbbbb"
     "   88ff88  "
     "   8bbbbb  "},
    {Icon::Grid, 12, 11, 3,
     "4bbbbbbbbbb4"
     "fb888ff88bbf"
     "f8   b8   8f"
     "f8   bb   8f"
     "fb444bb448bf"
     "fbffffffffff"
     "f84 4bb4  8f"
     "f8   bb   8f"
     "f8   bb   8f"
     "bbbbbffbbbfb"
     "48888b88bb84"},
    {Icon::Save, 10, 13, 3,
     "488888888 "
     "bbfbbbbbfb"
     "f b8   b88"
     "f4b8   b8 "
     "f4bfffff8 "
     "f4        "
     "f4   88   "
     "f4  8ff8  "
     "f4  8ff8  "
     "f4   88   "
     "f8        "
     "bfffffffbb"
     " 444888848"},
    {Icon::Gear, 12, 13, 1,
     "    4884    "
     "    8fb8    "
     " 884bbfb844 "
     "4bbbffbbbbf4"
     "8bbfb88bbff8"
     " bbb8  4ffb "
     " 8bb4  4bb8 "
     "4bfb8  8fbb4"
     "8bfbfbbfbbf8"
     "4bbbfffbfbf "
     " 444bffb 44 "
     "    8bf8    "
     "     44     "},
    {Icon::Info, 5, 11, 2,
     " bb  "
     "     "
     "bfb  "
     "fff  "
     "4ff  "
     " ff  "
     " ff  "
     " ff  "
     "4ff4 "
     "ffff4"
     "bbb4 "},
    {Icon::Search, 11, 11, 3,
     "  ffffff   "
     " ff    ff  "
     " f      f  "
     "f       f  "
     "f       ff "
     "ff      f  "
     " f      f  "
     " ff    ff  "
     "   ffff ff "
     "         ff"
     "          f"},
    {Icon::ChevronDown, 10, 7, 4,
     "b8      8b"
     "bf8    8fb"
     " bf8  8f8 "
     "  bf88fb  "
     "  4bffb4  "
     "    bb    "
     "     4    "},
    {Icon::ChevronRight, 6, 11, 2,
     "88    "
     "bf8   "
     "4bf8  "
     " 4bf8 "
     "   bf8"
     "   8fb"
     "  4bf8"
     " 4ff8 "
     "4ff4  "
     "bf4   "
     "84    "},
    {Icon::FolderOpen, 13, 10, 3,
     " 34442       "
     "2bcefc6      "
     "2deeefedccc  "
     " eeffffeddc  "
     " fd5555555532"
     " e9eddeeeefdb"
     " b6eeeffffed4"
     " 6dfffffffeb "
     " 8ffffffffe4 "
     "1bffffffeec  "},
    {Icon::Folder, 12, 11, 3,
     "4bbdc7      "
     "ffffff75543 "
     "ffffffffffeb"
     "ffffffffffee"
     "ffffffeffefe"
     "fffffffffeff"
     "ffffffffffff"
     "ffffffffffff"
     "ffffffffffff"
     "cffffffffffd"
     "39aabaaaaa73"},
    {Icon::Pencil, 14, 13, 2,
     "        3293  "
     "        3def6 "
     "      226defd "
     "      4fb4dfc "
     "     3ebca6c  "
     "    5f87ff8   "
     "  25ea6efd2   "
     "  4db6eff2    "
     " 3eeeefc      "
     " 5b4efa       "
     "1996dd3       "
     "1ceb92        "
     "1221          "},
    {Icon::Caret, 5, 3, 6,
     "bfffb"
     " bff "
     "  b  "},
    {Icon::CaretUp, 5, 3, 6,
     "  b  "
     " bff "
     "bfffb"},
    {Icon::Person, 16, 16, 0,
     "00000000000034382830000000000000"
     "00000000003ed5e4ddcd390000000000"
     "0000000044cc95948e8eda3700000000"
     "00000000378fb5b4b2b3913b00000000"
     "000000005dbcb5b7b5b3bd5f00000000"
     "0000000058d1b0afadaed15a00000000"
     "00000000006fd5e9ead6710000000000"
     "000000003a375d6c6b5c383b00000000"
     "00000032ee49d1e9ead24aea43000000"
     "000039ac3a6694d1d193673cac370000"
     "0033ac3b67909594939491683ca83e00"
     "2ddecb398cac979a9a94a8a936d3d739"
     "2eec4098acbcbab8b8b3b2ab9445ed36"
     "1f3d33d2bcb7bfb6b0b0adb0d8303400"
     "00002ecbd6d8e9e9e7eadcdbda300000"
     "000000002a34302d2d2f313228000000",
     true},
    {Icon::PersonSmall, 8, 8, 0,
     "0000000000000000"
     "00003b8e9a330000"
     "000054b4ad610000"
     "0000386265350000"
     "003e36d3d2463800"
     "34419f9a99944200"
     "3c39abb3b6ac4300"
     "0034324136003700",
     true},
};

}
