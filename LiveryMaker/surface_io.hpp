#pragma once
#include "core.hpp"
#include <cairo.h>
namespace livery {
inline void saveSurface(cairo_surface_t *surface, const fs::path &path) {
    Bytes bytes;
    auto status = cairo_surface_write_to_png_stream(
        surface,
        +[](void *closure, const unsigned char *data, unsigned length) {
            try {
                auto &out = *static_cast<Bytes *>(closure);
                out.insert(out.end(), data, data + length);
                return CAIRO_STATUS_SUCCESS;
            } catch (...) {
                return CAIRO_STATUS_WRITE_ERROR;
            }
        },
        &bytes);
    require(status == CAIRO_STATUS_SUCCESS, "Cannot encode PNG surface");
    write(path, bytes);
}
} // namespace livery
