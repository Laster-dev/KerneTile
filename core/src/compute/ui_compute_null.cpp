#include "ui_compute.hpp"

namespace kernetile::compute {
void prewarm(void*, bool) {}
std::unique_ptr<Backend> create(void*, void*, bool, bool) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target&) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d11(const ExternalD3D11Target&) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target&) { return nullptr; }
}
