#include "car_preview.hpp"
#include "multiplier_style.hpp"
#include "mod_appearance.hpp"
#include <iostream>
#include <limits>
using namespace livery;
int main(int argc, char **argv) {
    try {
        Image image{2, 2, Bytes(16, 255)};
        std::array<std::array<double, 3>, 4> quad{{{0, 0, 1}, {4, 0, 1}, {4, 4, 1}, {0, 4, 1}}};
        std::vector<double> depth(16, 2);
        std::vector<uint32_t> pixels(16, 0xff123456);
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(
            std::all_of(pixels.begin(), pixels.end(), [](uint32_t p) { return p == 0xff123456; }),
            "HUD leaked through car depth");
        std::fill(depth.begin(), depth.end(), 0);
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(
            std::all_of(pixels.begin(), pixels.end(), [](uint32_t p) { return p == 0xffffffff; }),
            "Visible HUD not rasterized");
        std::fill(image.pixels.begin(), image.pixels.end(), 0);
        auto previous = pixels;
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(pixels == previous, "Transparent HUD changed image");
        std::cout << "PASS HUD depth rejection, visibility and alpha\n";
        image.pixels.clear();
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(pixels == previous, "Truncated HUD image changed pixels");
        image = {0, 0, {}};
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(pixels == previous, "Empty HUD image changed pixels");
        image = {2, 2, Bytes(16, 255)};
        quad[0][0] = std::numeric_limits<double>::quiet_NaN();
        rasterHud(image, quad, 4, 4, depth, pixels);
        require(pixels == previous, "Non-finite HUD coordinates changed pixels");
        PreviewProjection zero;
        auto delta = zero.screenDelta(1, 1);
        require(delta.x == 0 && delta.y == 0 && delta.z == 0,
                "Zero projection scale produced a nonzero delta");
        if (argc == 3) {
            Archive a((fs::path(argv[1]) / "vfs.zip").u8string());
            ImportedMod mod({}, &a);
            ModAppearance appearance(mod, a, displayNames(a));
            auto car = decodeModel(asset(a, "graphics/vehicles/alf/lod0_livery.bdae"));
            auto nodes = decodeModel(asset(a, "graphics/vehicles/alf/nodes.bdae"));
            fs::create_directories(argv[2]);
            Bytes results[2];
            for (int style = 0; style < 2; style++) {
                auto hud = carHudPreview(
                    multiplierStyleBatch(stockHudStyle(a, 1), stockHudStyle(a, style)));
                require(hud.meter.pixels == carHudPreview(stockHudStyle(a, 1)).meter.pixels,
                        "Bracket choice changed preview boost meter");
                require(hud.multiplier.width == 96 && hud.meter.width == 256,
                        "HUD cell size wrong");
                auto *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1000, 700);
                auto *cr = cairo_create(surface);
                cairo_set_source_rgb(cr, .06, .07, .09);
                cairo_paint(cr);
                drawCar(cr, car, *appearance.colors, appearance.selection("alf", 0), 1000, 700,
                        3.14159, 1, nullptr, nullptr, -1, .3, nullptr, 0, 0, nullptr, &hud, &nodes);
                cairo_destroy(cr);
                cairo_surface_flush(surface);
                auto *data = cairo_image_surface_get_data(surface);
                results[style] = Bytes(data, data + 700 * cairo_image_surface_get_stride(surface));
                saveSurface(surface,
                            fs::u8path(argv[2]) / (style ? "two-top.png" : "four-brackets.png"));
                cairo_surface_destroy(surface);
            }
            require(results[0] != results[1], "Bracket style did not change rendered car HUD");
            auto &meters = stockMeterStyles();
            int bolt =
                int(std::distance(meters.begin(), std::find(meters.begin(), meters.end(), "hon")));
            require(bolt > 0 && bolt < int(meters.size()), "Bolt meter style missing");
            auto baseHud = carHudPreview(stockHudStyle(a, 1));
            for (int style = 0; style < int(meters.size()); style++) {
                auto expected = carHudPreview(stockMeterStyle(a, style));
                auto swapped =
                    carHudPreview(meterStyleBatch(stockHudStyle(a, 1), stockMeterStyle(a, style)));
                require(swapped.meter.pixels == expected.meter.pixels &&
                            swapped.multiplier.pixels == baseHud.multiplier.pixels,
                        "Meter style composition failed");
                require(identifyMeterStyle(a, meterStyleBatch(stockHudStyle(a, 1),
                                                              stockMeterStyle(a, style))) == style,
                        "Meter style identification failed");
            }
            auto meterHud =
                carHudPreview(meterStyleBatch(stockHudStyle(a, 1), stockMeterStyle(a, bolt)));
            auto *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1000, 700);
            auto *cr = cairo_create(surface);
            cairo_set_source_rgb(cr, .06, .07, .09);
            cairo_paint(cr);
            drawCar(cr, car, *appearance.colors, appearance.selection("alf", 0), 1000, 700, 3.14159,
                    1, nullptr, nullptr, -1, .3, nullptr, 0, 0, nullptr, &meterHud, &nodes);
            cairo_destroy(cr);
            cairo_surface_flush(surface);
            saveSurface(surface, fs::u8path(argv[2]) / "bolt-meter.png");
            cairo_surface_destroy(surface);
            std::cout << "PASS native car HUD composition, bracket styles and " << meters.size()
                      << " boost meter shapes\n";
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
