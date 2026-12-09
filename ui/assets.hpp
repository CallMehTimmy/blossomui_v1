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
     "  58898884  "
     " 9deeeeeee8 "
     "7dfeffd77de6"
     "deefee4  3ec"
     "deffee    ee"
     "cefeee5  6eb"
     "5deffeea9ed4"
     " 7eeeeeefd6 "
     "   455552   "},
    {Icon::Sliders, 12, 12, 2,
     "    2       "
     " 12cfc1 1   "
     "deec ceefeed"
     "467d9d656654"
     "   262 35   "
     "3455546dbb43"
     "cffefee92eed"
     " 2 2 14dd9  "
     "  297   3   "
     "79d7ca888886"
     "add4adcdddda"
     " 16eb       "},
    {Icon::Dropper, 12, 13, 2,
     "        485 "
     "       6eee8"
     "      6efffd"
     "    8befefec"
     "    7eefeee3"
     "   376efed4 "
     "  4ec 7fe4  "
     " 4dc 266d4  "
     " dc 2eb 2   "
     "4e43dd2     "
     "6eded2      "
     "dd982       "
     "41          "},
    {Icon::User, 12, 13, 2,
     "    3772    "
     "   4eeee4   "
     "   beefec   "
     "   deeeee   "
     "   aeeee9   "
     "   2defd2   "
     "     44     "
     "   356652   "
     " 18eefefe9  "
     " 8eeeffffe8 "
     " efeeeeeefe "
     "3efeeeeeffe2"
     " 5655555555 "},
    {Icon::Globe, 12, 12, 2,
     "     4411   "
     "  6d4de4d5  "
     " 7e98ff99e7 "
     "4de5dfee6ed3"
     "244 3342 421"
     "def3ffee4eec"
     "eef3efef3efd"
     "bdd3dedd2dda"
     "255 5555 552"
     "1ef5cefd5ee2"
     " 5e97ee89e5 "
     "  4a2ee3b4  "},
    {Icon::Eye, 12, 10, 3,
     "     23     "
     "  19fccfa3  "
     " 2d8  2 8e2 "
     " d5 cfdb 6d "
     "99 7fd 97 99"
     "e3 9a2 59 2d"
     "7a 5c  c5 a7"
     " b9 9ff8 9c "
     "  ca3  3ab  "
     "   4dffd6   "},
    {Icon::Music, 12, 13, 2,
     "         156"
     "      37aded"
     "   48ceeeeee"
     "   eeeeeedee"
     "   eeeeb717e"
     "   eb4    7e"
     "   e6     7e"
     "   f6   5bde"
     " 24e6  5eefe"
     "6fee6  5eeed"
     "effe7   6c93"
     "8eed1       "
     " 34         "},
    {Icon::Bars, 12, 11, 3,
     "          39"
     "          4f"
     "        a24f"
     "        e44e"
     "     77 e54e"
     "     9a f54e"
     "  2a 9a f54f"
     "  4e 9a f54f"
     "a35e 9a f44f"
     "e54e 9a e54e"
     "82 8 45 8228"},
    {Icon::Quote, 12, 9, 4,
     " 4bb1   6bb "
     "5eeb   7edb "
     "ce     ec   "
     "ed65  2ec65 "
     "efeee 1eeeec"
     "efeee1 eeeee"
     "ffeef  feeee"
     "efeee  eefed"
     "28a83  48a91"},
    {Icon::Plug, 11, 13, 2,
     "  53  36   "
     "  c7  6d   "
     "  e8  7d   "
     "  63  36   "
     "2bccccccb2 "
     "2defffeec1 "
     " aeffeeea  "
     " 8dfeeed7  "
     "  ceeeec   "
     "  3bffb3   "
     "    bb     "
     "    99     "
     "    22     "},
    {Icon::Monitor, 12, 11, 3,
     "7eeeeeeeeed7"
     "e9565666667f"
     "f5        5e"
     "f4        5e"
     "f4        5e"
     "f4        6e"
     "fdeeeddeedef"
     "eeeeeeeeeeed"
     "5aaabefbaaa5"
     "   89ff87   "
     "  19baaab   "},
    {Icon::Grid, 12, 11, 3,
     "6bbbcccbccb5"
     "ea999ee999ae"
     "e8   a9   8e"
     "e7   aa   8f"
     "fa456bc556af"
     "feeeefeeeeee"
     "e9212bb3229e"
     "e8   aa   7f"
     "e8   aa   8f"
     "cddcdddcdddd"
     "499999999983"},
    {Icon::Save, 12, 13, 2,
     "3888888982  "
     "ccecabbdec3 "
     "f4c6   a99e2"
     "f4c7222b8 ac"
     "e4beffef7 4e"
     "e4 2  1   4f"
     "f4   77   4f"
     "e4  8ef7  5f"
     "e4  9ee9  5f"
     "e4  29a   5f"
     "d5        5e"
     "ceccccccccdc"
     " 4566555565 "},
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
