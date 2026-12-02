// Embedded JPEG decoding for glTF textures.
#include "model_import.hpp"
#include <iostream>
#include <jpeglib.h>
using namespace livery;
int main() {
    try {
        const unsigned width = 3, height = 2;
        std::array<unsigned char, width * height * 3> source{};
        for (unsigned y = 0; y < height; y++)
            for (unsigned x = 0; x < width; x++) {
                auto at = (y * width + x) * 3;
                source[at] = uint8_t(20 + x * 80);
                source[at + 1] = uint8_t(30 + y * 100);
                source[at + 2] = uint8_t(40 + (x + y) * 40);
            }
        jpeg_compress_struct encoder{};
        jpeg_error_mgr encoderError{};
        encoder.err = jpeg_std_error(&encoderError);
        jpeg_create_compress(&encoder);
        unsigned char *encoded = nullptr;
        unsigned long encodedSize = 0;
        jpeg_mem_dest(&encoder, &encoded, &encodedSize);
        encoder.image_width = width;
        encoder.image_height = height;
        encoder.input_components = 3;
        encoder.in_color_space = JCS_RGB;
        jpeg_set_defaults(&encoder);
        jpeg_set_quality(&encoder, 95, TRUE);
        jpeg_start_compress(&encoder, TRUE);
        while (encoder.next_scanline < height) {
            JSAMPROW row = source.data() + size_t(encoder.next_scanline) * width * 3;
            jpeg_write_scanlines(&encoder, &row, 1);
        }
        jpeg_finish_compress(&encoder);
        jpeg_destroy_compress(&encoder);
        Bytes jpeg(encoded, encoded + encodedSize);
        std::free(encoded);

        auto image = importer::decodeJPEG(jpeg);
        require(image.width == width && image.height == height, "JPEG dimensions changed");
        require(image.pixels.size() == size_t(width) * height * 4, "JPEG pixel buffer size changed");
        for (size_t i = 3; i < image.pixels.size(); i += 4)
            require(image.pixels[i] == 255, "JPEG alpha was not opaque");
        auto png = rr::encodePNG(image);
        require(png.size() > 8 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G',
                "JPEG was not converted to PNG");
        auto roundtrip = textures::decodePNG(png);
        require(roundtrip.width == width && roundtrip.height == height, "PNG round trip changed dimensions");
        std::cout << "PASS embedded JPEG decode and PNG conversion\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        return 1;
    }
}
