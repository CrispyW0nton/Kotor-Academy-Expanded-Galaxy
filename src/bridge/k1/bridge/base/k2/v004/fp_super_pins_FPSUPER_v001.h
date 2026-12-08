#pragma once
namespace kja_fpsuper {
struct Pin {
    const wchar_t* name;
    const char* sha256;
    const char* fpsuper2_sha256 = nullptr;
    const char* hvy13k_sha256 = nullptr;
    const char* hvy13l_sha256 = nullptr;
};
inline constexpr Pin pins[] = {
    {L"S_Female02.mdl", "3cffa73242f5150b5806c71a58924c356e964b9dc2cf636eb63531bc32536650",
     "fb139998c65991f31f7662f54bf80cb4657dc889e759a63722f80d0f186f39b9",
     "5cc6565623950936915cab785228abfba3d786ebaf427e2083521f63460fd5be",
     "f7489c725eeffcd91fe85036bc5c55f8642ebf5e1f732a80d758fc86e143e837"},
    {L"S_Female02.mdx", "73723be0b52c414ca0b04f31e3d32642901a31d88386140f3b1841026832e830"},
    {L"S_Female03.mdl", "301a92dbbc2febb35e8248a4e2d917dc9b3b843927e14df99d90ebbfc0e48b97",
     "ca6bca5a25fe5f9297d1a10fcb45c6895b160d59a6aea344bb42cbac66a8dbd7",
     "eeef1f5187ed7e985c5cfad261dcf0e4064af9dd9baf0f5b124e46f6fd0f0486",
     "81d1344006a92d3fe5f74ede02a391bee9ad1a02db865e4f34141f174403f5a2"},
    {L"S_Female03.mdx", "c143c89c32419a1250be294b17b5d58cc9fc2d5415cb45be695c7de0a7431f64"},
};
}
