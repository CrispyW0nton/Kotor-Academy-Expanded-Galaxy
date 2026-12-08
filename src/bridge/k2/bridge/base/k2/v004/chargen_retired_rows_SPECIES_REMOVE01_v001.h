#pragma once
// Exact hash-bound retired declarations; physical table rows are reserved.
namespace kja_species_remove01 {
inline constexpr const char* catalog_sha = "21774bcdcc65c5e48887d72ad11adaefa7605d490b163866b72d52b8c0f0afc9";
inline constexpr int heads[] = {
    204, 205, 206, 207, 208, 209, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269,
    270, 271, 272, 273, 274, 275, 276, 277, 278, 281, 284, 285, 290, 291, 300, 301, 306, 307, 312, 313, 318,
    319, 324, 325, 330, 331, 336, 337, 342, 345, 346, 351, 352, 357, 358, 363, 364, 369, 370, 375, 376, 379,
    380, 385, 386, 391, 392, 397, 400, 401, 406, 407, 412, 413, 418, 419, 424, 425, 430, 433, 434, 439, 442,
    443, 448, 449, 454, 455, 460, 463, 466, 467, 472, 473, 478, 479, 484, 485, 490, 491, 496, 497, 506};
inline constexpr int heads_count = 104;
inline int next_heads(int row) {
    for (int retired : heads) {
        if (retired == row) ++row;
    }
    return row;
}
inline constexpr int portraits[] = {80,  83,  84,  85,  86,  87,  88,  143, 144, 149, 150, 153, 154, 159, 160, 185, 186,
                                    187, 188, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
                                    224, 225, 226, 227, 228, 229, 230, 231, 233, 236, 239, 244, 247, 250, 253, 256, 259,
                                    262, 265, 268, 271, 274, 277, 280, 283, 285, 288, 291, 294, 297, 300, 303, 306, 309,
                                    312, 315, 318, 321, 324, 327, 330, 333, 336, 339, 342, 345, 348, 351, 356};
inline constexpr int portraits_count = 83;
inline int next_portraits(int row) {
    for (int retired : portraits) {
        if (retired == row) ++row;
    }
    return row;
}
inline constexpr const char* supplement_catalog_sha =
    "7f7920590cec0b9d4b7ce01651f4e48471ded873e60115fbd34bf57872b2173d";
inline constexpr int supplement_heads[] = {
    204, 205, 206, 207, 208, 209, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269,
    270, 271, 272, 273, 274, 275, 276, 277, 278, 281, 284, 285, 290, 291, 300, 301, 306, 307, 312, 313, 318,
    319, 324, 325, 330, 331, 336, 337, 342, 345, 346, 351, 352, 357, 358, 363, 364, 369, 370, 375, 376, 379,
    380, 385, 386, 391, 392, 397, 400, 401, 406, 407, 412, 413, 418, 419, 424, 425, 430, 433, 434, 439, 442,
    443, 448, 449, 454, 455, 460, 463, 466, 467, 472, 473, 478, 479, 484, 485, 490, 491, 496, 497, 506, 631,
    632, 633, 634, 635, 636, 637, 639, 640, 641, 642, 643, 644, 645, 646, 647, 648, 649, 650, 651, 652, 653,
    654, 655, 656, 657, 658, 659, 660, 661, 662, 663, 664, 665, 666, 667, 668, 669, 670, 671, 672, 674, 676,
    678, 680, 681, 682, 684, 685, 686, 687, 688, 689, 690, 691, 692, 693, 694, 695, 696, 697, 698, 699, 700,
    701, 702, 703, 709, 711, 712, 713, 714, 716, 717, 718, 720, 721, 722, 723, 725, 726, 727, 729};
inline constexpr int supplement_heads_count = 187;
inline int heads_total(bool supplement) {
    return supplement ? supplement_heads_count : heads_count;
}
inline int next_supplement_heads(int row) {
    for (int retired : supplement_heads) {
        if (retired == row) ++row;
    }
    return row;
}
inline constexpr int supplement_portraits[] = {
    80,  83,  84,  85,  86,  87,  88,  143, 144, 149, 150, 153, 154, 159, 160, 185, 186, 187, 188, 209, 210, 211,
    212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 233, 236,
    239, 244, 247, 250, 253, 256, 259, 262, 265, 268, 271, 274, 277, 280, 283, 285, 288, 291, 294, 297, 300, 303,
    306, 309, 312, 315, 318, 321, 324, 327, 330, 333, 336, 339, 342, 345, 348, 351, 356, 495, 496};
inline constexpr int supplement_portraits_count = 85;
inline int portraits_total(bool supplement) {
    return supplement ? supplement_portraits_count : portraits_count;
}
inline int next_supplement_portraits(int row) {
    for (int retired : supplement_portraits) {
        if (retired == row) ++row;
    }
    return row;
}

}
