// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once
#include <cstdint>

/// [src], [w] x [h], twice as large: [dst] holds 2w x 2h. Only colours that were there, edges kept sharp.
void Magnify(const uint32_t* src, int w, int h, uint32_t* dst);
