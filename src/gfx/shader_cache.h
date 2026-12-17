#pragma once

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace mc::gfx {

// Thread-safe persistent DXBC shader cache (%LOCALAPPDATA%\ModernCore\dxbc_cache_v1.bin).
// Eliminates D3DCompile startup/streaming stalls across all built-in and transpiled shaders.
bool ShaderCacheLookup(const char *src, size_t len, const char *entry, const char *profile,
                       std::vector<uint8_t> &outDxbc);
void ShaderCacheStore(const char *src, size_t len, const char *entry, const char *profile,
                      const std::vector<uint8_t> &dxbc);
void ShaderCacheFlush();

} // namespace mc::gfx
