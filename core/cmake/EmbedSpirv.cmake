file(READ "${INPUT}" shader HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])([0-9a-f][0-9a-f])([0-9a-f][0-9a-f])([0-9a-f][0-9a-f])" "0x\\4\\3\\2\\1,\n" words "${shader}")
# glslang can lower RWTexture2D<unorm float4> to Rgba32f, incompatible
# with VK_FORMAT_R8G8B8A8_UNORM. Match the complete 9-word OpTypeImage for
# single-sample 2D storage, preserving IDs. ImageFormat Rgba32f = 1, Rgba8 = 4.
set(storage_2d "0x00090019,\n0x[0-9a-f]+,\n0x[0-9a-f]+,\n0x00000001,\n0x00000000,\n0x00000000,\n0x00000000,\n0x00000002,\n")
string(REGEX REPLACE "(${storage_2d})0x00000001," "\\10x00000004," words "${words}")
if(NOT words MATCHES "${storage_2d}0x00000004,")
    message(FATAL_ERROR "Expected an rgba8 2D storage image in the UI compute shader")
endif()
file(WRITE "${OUTPUT}" "#pragma once\n#include <cstdint>\ninline constexpr uint32_t ui_compute_spirv[] = {\n${words}};\n")
