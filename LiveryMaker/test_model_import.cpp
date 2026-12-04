#include "model_import.hpp"
#include "mod_appearance.hpp"
#include "economy.hpp"
#include "car_template.hpp"
#include <iostream>
using namespace livery;
namespace im = livery::importer;
static Bytes tinyPNG() {
    Image image{1, 1, Bytes{255, 32, 16, 255}};
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = 1;
    png.height = 1;
    png.format = PNG_FORMAT_RGBA;
    png_alloc_size_t size = 0;
    require(png_image_write_to_memory(&png, nullptr, &size, 0, image.pixels.data(), 0, nullptr) !=
                0,
            "PNG size failed");
    Bytes encoded(size);
    require(png_image_write_to_memory(&png, encoded.data(), &size, 0, image.pixels.data(), 0,
                                      nullptr) != 0,
            "PNG write failed");
    encoded.resize(size);
    png_image_free(&png);
    return encoded;
}
static Bytes fixture(Json node = Json::object(), bool badIndex = false,
                     Json animations = Json::array(), Json skins = Json::array()) {
    Bytes bin;
    for (auto p : std::vector<im::P>{{-1, 0, -2}, {1, 0, -2}, {0, 1, 2}})
        for (double x : p)
            im::putFloat(bin, x);
    for (unsigned i : {0u, 1u, badIndex ? 8u : 2u})
        put16(bin, i);
    bin.resize(44);
    auto png = tinyPNG();
    auto imageOffset = bin.size();
    bin.insert(bin.end(), png.begin(), png.end());
    while (bin.size() % 4)
        bin.push_back(0);
    Json d = {
        {"asset",
         {{"version", "2.0"},
          {"extras",
           {{"title", "Test model"},
            {"author", "Test Author"},
            {"license", "CC-BY-4.0"},
            {"source", "https://example.invalid/model"}}}}},
        {"buffers", Json::array({{{"byteLength", bin.size()}}})},
        {"bufferViews",
         Json::array({{{"buffer", 0}, {"byteOffset", 0}, {"byteLength", 36}},
                      {{"buffer", 0}, {"byteOffset", 36}, {"byteLength", 6}},
                      {{"buffer", 0}, {"byteOffset", imageOffset}, {"byteLength", png.size()}}})},
        {"accessors",
         Json::array(
             {{{"bufferView", 0}, {"componentType", 5126}, {"count", 3}, {"type", "VEC3"}},
              {{"bufferView", 1}, {"componentType", 5123}, {"count", 3}, {"type", "SCALAR"}}})},
        {"meshes", Json::array({{{"primitives", Json::array({{{"attributes", {{"POSITION", 0}}},
                                                              {"indices", 1},
                                                              {"material", 0}}})}}})},
        {"scenes", Json::array({{{"nodes", Json::array({0})}}})},
        {"scene", 0},
        {"images", Json::array({{{"bufferView", 2}, {"mimeType", "image/png"}}})},
        {"textures", Json::array({{{"source", 0}}})},
        {"materials",
         Json::array({{{"name", "UpCar_M1"},
                       {"pbrMetallicRoughness", {{"baseColorTexture", {{"index", 0}}}}}}})}};
    node["mesh"] = 0;
    d["nodes"] = Json::array({node});
    d["animations"] = std::move(animations);
    d["skins"] = std::move(skins);
    auto j = d.dump();
    while (j.size() % 4)
        j += ' ';
    Bytes bytes;
    put32(bytes, 0x46546c67);
    put32(bytes, 2);
    put32(bytes, 12 + 8 + j.size() + 8 + bin.size());
    put32(bytes, j.size());
    put32(bytes, 0x4e4f534a);
    append(bytes, j);
    put32(bytes, bin.size());
    put32(bytes, 0x004e4942);
    bytes.insert(bytes.end(), bin.begin(), bin.end());
    return bytes;
}
template <class F> static void rejects(F f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception &) {
        failed = true;
    }
    require(failed, "Invalid input was accepted");
}
int main(int argc, char **argv) {
    try {
        auto basic = im::readGLB(fixture());
        require(basic.triangles == 1 && basic.parts[0].uv.size() == 3, "Basic GLB failed");
        require(basic.materials.size() == 1 && basic.materials[0].name == "UpCar_M1" &&
                    basic.materials[0].image == 0,
                "GLB material or image parse failed");
        require(basic.images.size() == 1 && basic.parts[0].materialIndex == 0,
                "GLB primitive material failed");
        require(basic.title == "Test model" && basic.author == "Test Author" &&
                    basic.license == "CC-BY-4.0" &&
                    basic.sourceUrl == "https://example.invalid/model",
                "GLB attribution metadata failed");
        auto translated = im::readGLB(fixture({{"translation", {5, 2, 3}}, {"scale", {2, 1, 1}}}));
        require(translated.parts[0].positions[0] == im::P{3, 2, 1}, "TRS transform failed");
        auto mirrored = im::readGLB(fixture({{"scale", {-1, 1, 1}}}));
        require(mirrored.parts[0].indices == std::vector<uint32_t>({0, 2, 1}),
                "Mirrored winding failed");
        rejects([] { im::readGLB(fixture({}, true)); });
        rejects([] { im::readGLB(fixture({{"scale", {0, 1, 1}}})); });
        auto truncated = fixture();
        truncated.pop_back();
        rejects([&] { im::readGLB(truncated); });
        auto animated = im::readGLB(fixture(Json::object(), false, Json::array({Json::object()})));
        require(animated.triangles == 1, "Animated static GLB was refused");
        rejects([] {
            im::readGLB(
                fixture(Json::object(), false, Json::array(), Json::array({Json::object()})));
        });
        require(std::abs(half(im::toHalf(.37)) - .37) < .001, "Half writer round trip failed");
        im::Source planSource;
        planSource.materials.push_back({"Chrome_M", 0});
        planSource.materials.push_back({"FrontChromes_M", 0});
        im::Part chrome;
        chrome.role = im::Metal;
        chrome.materialIndex = 0;
        chrome.name = "Sidechrome1_LP";
        im::Part rim;
        rim.role = im::Wheels;
        rim.materialIndex = 0;
        rim.name = "Wheel_LP";
        im::Part tyre;
        tyre.role = im::Wheels;
        tyre.materialIndex = 0;
        tyre.name = "CWheel_LP";
        im::Part interior;
        interior.role = im::Interior;
        interior.materialIndex = 0;
        interior.name = "Seat_LP";
        im::Part grille;
        grille.role = im::Metal;
        grille.materialIndex = 0;
        grille.name = "Frontchromemask_LP";
        im::Part headlight;
        headlight.role = im::Metal;
        headlight.materialIndex = 0;
        headlight.name = "BackChromelamp_LP";
        im::Part front;
        front.role = im::Metal;
        front.materialIndex = 1;
        front.name = "FrontBumper_LP";
        planSource.parts = {chrome, rim, tyre, interior, grille, headlight, front};
        auto plan = im::defaultPlan(planSource, "dod");
        std::set<std::string> categories;
        for (auto &m : plan.materials)
            categories.insert(m.category);
        require(categories == std::set<std::string>(
                                  {"wheel", "chrome", "interior", "grille", "headlight", "front"}),
                "Automatic material categories failed");
        require(plan.partMaterial[0] >= 0 && plan.partMaterial[1] >= 0 &&
                    plan.partMaterial[2] == -1 && plan.partMaterial[3] >= 0 &&
                    plan.partMaterial[4] >= 0 && plan.partMaterial[5] >= 0 &&
                    plan.partMaterial[6] >= 0,
                "Automatic part texture binding failed");
        require(plan.materials[plan.partMaterial[1]].texture == "dod_wheel" &&
                    plan.materials[plan.partMaterial[0]].texture == "dod_chrome" &&
                    plan.materials[plan.partMaterial[4]].texture == "dod_grille" &&
                    plan.materials[plan.partMaterial[5]].texture == "dod_headlight",
                "Automatic texture names failed");
        im::Source keep;
        im::SourceMaterial bun;
        bun.name = "Bottom_Bun";
        bun.baseColor = {.8, .4, .1, 1};
        im::SourceMaterial ketchup;
        ketchup.name = "ketchup";
        ketchup.alpha = true;
        ketchup.baseColor = {.8, .005, 0, 1};
        keep.materials = {bun, ketchup};
        im::Part bunPart;
        bunPart.role = im::Body;
        bunPart.materialIndex = 0;
        im::Part ketchupPart;
        ketchupPart.role = im::Glass;
        ketchupPart.materialIndex = 1;
        keep.parts = {bunPart, ketchupPart};
        auto keepPlan = im::defaultPlan(keep, "pwg", true);
        require(keepPlan.materials.size() == 2 && keepPlan.partMaterial[0] == 0 &&
                    keepPlan.partMaterial[1] == 1,
                "Imported part colors were not assigned per material");
        require(keepPlan.materials[0].solid && keepPlan.materials[0].name == "pwg_p0" &&
                    keepPlan.materials[1].templateMaterial == "glass" &&
                    keepPlan.materials[1].solid,
                "Imported part color metadata failed");
        using Quality = im::Options::Quality;
        require(im::qualityTextureSize(1024, "chrome", Quality::Light) == 512 &&
                    im::qualityTextureSize(1024, "chrome", Quality::Vanilla) == 1024 &&
                    im::qualityTextureSize(512, "chrome", Quality::High) == 1024 &&
                    im::qualityTextureSize(1024, "chrome", Quality::Full) == 2048 &&
                    im::qualityTextureSize(512, "wheel", Quality::Full) == 1024,
                "Quality texture sizes failed");
        Bytes hull(20 + 4 * 12 + 1 * 6 + 32, 0);
        auto set16 = [&](size_t at, uint16_t value) {
            hull[at] = uint8_t(value);
            hull[at + 1] = uint8_t(value >> 8);
        };
        set16(0, 279);
        set16(2, 4);
        set32(hull, 4, 1);
        for (int i = 0; i < 4; i++) {
            im::floatAt(hull, 20 + i * 12, i == 0 || i == 3 ? -1. : 1.);
            im::floatAt(hull, 24 + i * 12, i < 2 ? -1. : 1.);
            im::floatAt(hull, 28 + i * 12, i == 0 || i == 1 ? -1. : 1.);
        }
        set16(68, 0);
        set16(70, 1);
        set16(72, 2);
        size_t hullEnd = 74;
        im::floatAt(hull, hullEnd, -1.1);
        im::floatAt(hull, hullEnd + 4, -1.1);
        im::floatAt(hull, hullEnd + 8, -1.1);
        im::floatAt(hull, hullEnd + 12, 2.2);
        im::floatAt(hull, hullEnd + 16, 2.2);
        im::floatAt(hull, hullEnd + 20, 2.2);
        auto fitted = im::fitCollision(hull, -2, 2, -4, 4, 5);
        float xs[4], ys[4], zs[4];
        for (int i = 0; i < 4; i++) {
            xs[i] = f32(fitted, 20 + i * 12);
            ys[i] = f32(fitted, 24 + i * 12);
            zs[i] = f32(fitted, 28 + i * 12);
        }
        require(std::abs(*std::min_element(xs, xs + 4) + 2) < 1e-5 &&
                    std::abs(*std::max_element(xs, xs + 4) - 2) < 1e-5,
                "Collision width fit failed");
        require(std::abs(*std::min_element(ys, ys + 4) + 1) < 1e-5 &&
                    std::abs(*std::max_element(ys, ys + 4) - 1) < 1e-5,
                "Collision height must stay donor-sized");
        require(std::abs(*std::min_element(zs, zs + 4) + 4) < 1e-5 &&
                    std::abs(*std::max_element(zs, zs + 4) - 4) < 1e-5,
                "Collision length fit failed");
        require(std::abs(f32(fitted, hullEnd) + 2.2) < 1e-4 &&
                    std::abs(f32(fitted, hullEnd + 12) - 4.4) < 1e-4,
                "Collision broadphase box failed");
        require(std::abs(f32(fitted, hullEnd + 4) + 1.1) < 1e-4 &&
                    std::abs(f32(fitted, hullEnd + 16) - 2.2) < 1e-4,
                "Collision broadphase height changed");
        {
            Json colors = Json::array();
            for (int i = 0; i < 3; i++)
                colors.push_back({{"name", ""}, {"hash", 5387}, {"type", 1}, {"value", 10.0}});
            Json fields = Json::array();
            auto field = [&](const char *n) {
                return Json{{"name", n}, {"hash", configNameHash(n)}};
            };
            auto scalar = [&](const char *n, Json value) {
                auto f = field(n);
                f["type"] = value.is_string() ? 0 : 1;
                f["value"] = std::move(value);
                return f;
            };
            auto color = [&](const char *n) {
                auto f = field(n);
                f["type"] = 2;
                f["value"] = colors;
                return f;
            };
            fields.push_back(scalar("packName", "oldpack"));
            fields.push_back(scalar("livery", 1.0));
            fields.push_back(scalar("packPrice", 100.0));
            fields.push_back(color("col0"));
            fields.push_back(color("col1"));
            fields.push_back(color("col2"));
            Json pack = field("");
            pack["type"] = 2;
            pack["value"] = fields;
            Json car = field("alf");
            car["type"] = 2;
            car["value"] = Json::array({pack});
            Json paints = field("Paints");
            paints["type"] = 2;
            paints["value"] = Json::array({car});
            auto cfg = configEncode(Json::array({paints}));
            auto added = im::addPaintPack(cfg, "alf", "testpack");
            require(added.has_value() && added->index == 1, "Paint pack index failed");
            auto tree = cfgValue(Json::parse(Config(added->cfg).json()));
            auto &packs = tree.at("Paints").at("alf");
            require(
                packs.size() == 2 && packs.back().value("packName", std::string()) == "testpack" &&
                    packs.back().value("livery", 0) == 0 && packs.back().value("packPrice", 0) == 1,
                "Paint pack fields failed");
            require(added->pack.value("packName", std::string()) == "testpack" &&
                        added->pack.at("col0").size() == 3,
                    "Lua paint table failed");
            auto roots = Json::parse(Config(cfg).json());
            auto &carNode = configNamed(configNamed(roots, "Paints")["value"], "alf");
            Json copy = carNode["value"].at(0);
            for (int i = 1; i < 9; i++)
                carNode["value"].push_back(copy);
            auto full = im::addPaintPack(configEncode(roots), "alf", "fullpack");
            require(full.has_value() && full->overwroteDefault && full->index == 0,
                    "Nine-pack paint did not overwrite the default");
            auto fullPacks = cfgValue(Json::parse(Config(full->cfg).json())).at("Paints").at("alf");
            require(fullPacks.size() == 9 &&
                        fullPacks.at(0).value("packName", std::string()) == "fullpack" &&
                        fullPacks.at(0).value("livery", 0) == 0 &&
                        fullPacks.at(0).value("packPrice", 0) == 1,
                    "Nine-pack overwrite fields failed");
            auto mask = im::neutralPaintMask();
            require(mask.name == "carpaint_occspec" && mask.width == 512 && mask.fourcc == "DXT1",
                    "Paint mask metadata failed");
            auto maskImage = decodeDDS(mask);
            for (size_t i = 0; i < maskImage.pixels.size(); i += 4)
                require(maskImage.pixels[i] == 255 && maskImage.pixels[i + 1] == 255 &&
                            maskImage.pixels[i + 2] == 0 && maskImage.pixels[i + 3] == 255,
                        "Paint mask is not uniform yellow");
        }
        std::cout << "Synthetic GLB transforms, bounds, indices and half-floats passed\n";
        if (argc == 4) {
            Archive archive((fs::path(argv[1]) / "vfs.zip").u8string());
            auto source = im::readGLB(read(argv[2]));
            auto candidates = im::donors(archive, source.bounds.size());
            require(candidates.size() >= 10, "Donor coverage missing");
            size_t passed = 0;
            for (auto &d : candidates) {
                try {
                    im::Options full;
                    full.decimate = false;
                    auto result = im::convert(
                        source,
                        im::stockAsset(archive, "graphics/vehicles/" + d.id + "/lod0_livery.bdae"),
                        full);
                    require(result.report.at("imported_triangles") == source.triangles,
                            "Lost input triangles");
                    std::cout << "Converted " << d.name << " (" << d.id << ")\n";
                    passed++;
                } catch (const std::exception &e) {
                    std::cout << "Rejected " << d.name << ": " << e.what() << "\n";
                }
            }
            require(passed > 0, "No donor converted");
            auto chosen = std::find_if(candidates.begin(), candidates.end(),
                                       [](auto &d) { return d.id == "alf"; });
            require(chosen != candidates.end(), "Missing Pulse");
            {
                bool sourceWheels = false;
                for (auto &p : source.parts)
                    if (p.role == im::Wheels)
                        sourceWheels = true;
                if (!sourceWheels) {
                    std::cout << "Height test skipped: no imported wheel roles\n";
                } else {
                    auto original =
                        im::stockAsset(archive, "graphics/vehicles/alf/lod0_livery.bdae");
                    im::Options baseOptions;
                    baseOptions.decimate = false;
                    auto base = im::convert(source, original, baseOptions);
                    im::Options adjusted;
                    adjusted.decimate = false;
                    adjusted.bodyHeightScale = 1.25;
                    adjusted.bodyHeightOffset = .15;
                    auto tall = im::convert(source, original, adjusted);
                    auto baseLo = base.report.at("body_lo")[1].get<double>(),
                         baseHi = base.report.at("body_hi")[1].get<double>(),
                         tallLo = tall.report.at("body_lo")[1].get<double>(),
                         tallHi = tall.report.at("body_hi")[1].get<double>();
                    require(std::abs(tallLo - baseLo - .15) < .001,
                            "Body height offset did not move the body base");
                    require(std::abs(tallHi - (baseHi + (baseHi - baseLo) * .25 + .15)) < .01,
                            "Body height scale did not stretch the body from its base");
                    require(tall.report.at("wheel_lo") == base.report.at("wheel_lo") &&
                                tall.report.at("wheel_hi") == base.report.at("wheel_hi"),
                            "Height controls changed wheel placement");
                }
            }
            {
                im::Plan bad;
                im::MaterialBinding binding;
                binding.name = std::string(80, 'x');
                binding.category = "body";
                binding.templateMaterial = im::donorMaterialNames(archive, chosen->id).front();
                bad.materials.push_back(binding);
                bool rejected = false;
                try {
                    im::convert(source,
                                im::stockAsset(archive, "graphics/vehicles/" + chosen->id +
                                                            "/lod0_livery.bdae"),
                                im::Options{}, bad);
                } catch (const std::exception &error) {
                    rejected = std::string(error.what()).find("Material name") != std::string::npos;
                }
                require(rejected, "Long material name was accepted");
            }
            im::exportModel(archive, source, *chosen, {}, argv[3], "Imported Impala Test");
            ImportedMod mod(argv[3], &archive);
            require(mod.cars.count("alf"), "Export did not reimport");
            auto labels =
                displayNamesFrom([&](const std::string &p) { return mod.assetBytes(p, archive); });
            require(localized(labels, "car_alf") == "Imported Impala Test", "Name export failed");
            ModAppearance appearance(mod, archive, labels);
            require(!appearance.paints.empty(), "Paint editor cannot open export");
            auto originalCollision = im::stockAsset(archive, "graphics/vehicles/alf/collision.hzc");
            auto fittedCollision = mod.assetBytes("graphics/vehicles/alf/collision.hzc", archive);
            require(fittedCollision != originalCollision, "Collision hull was not fitted");
            require(fittedCollision.size() == originalCollision.size() &&
                        u16(fittedCollision, 2) == u16(originalCollision, 2) &&
                        u32(fittedCollision, 4) == u32(originalCollision, 4),
                    "Collision hull topology changed");
            require(mod.assetBytes("graphics/vehicles/alf/collision.btinfo", archive) ==
                        im::stockAsset(archive, "graphics/vehicles/alf/collision.btinfo"),
                    "Collision properties changed");
            {
                auto collisionTop = [](const Bytes &hull) {
                    double top = -1e30;
                    for (uint16_t i = 0; i < u16(hull, 2); i++)
                        top = std::max(top, double(f32(hull, 24 + size_t(i) * 12)));
                    return top;
                };
                auto collisionBottom = [](const Bytes &hull) {
                    double bottom = 1e30;
                    for (uint16_t i = 0; i < u16(hull, 2); i++)
                        bottom = std::min(bottom, double(f32(hull, 24 + size_t(i) * 12)));
                    return bottom;
                };
                im::Options tallOptions;
                tallOptions.bodyHeightScale = 1.4;
                tallOptions.bodyHeightOffset = .4;
                auto tallPath = std::string(argv[3]) + "-tall-collision";
                im::exportModel(archive, source, *chosen, tallOptions, tallPath,
                                "Tall Collision Test");
                ImportedMod tall(tallPath, &archive);
                auto tallHull = tall.assetBytes("graphics/vehicles/alf/collision.hzc", archive);
                auto donorHull = im::stockAsset(archive, "graphics/vehicles/alf/collision.hzc");
                require(std::abs(collisionTop(tallHull) - collisionTop(donorHull)) < 1e-5 &&
                            std::abs(collisionBottom(tallHull) - collisionBottom(donorHull)) < 1e-5,
                        "Tall body changed collision height");
                auto tallModel =
                    decodeModel(tall.assetBytes("graphics/vehicles/alf/lod0_livery.bdae", archive));
                auto baseModel =
                    decodeModel(mod.assetBytes("graphics/vehicles/alf/lod0_livery.bdae", archive));
                require(im::dimensions(tallModel)[1] > im::dimensions(baseModel)[1] + .05,
                        "Tall collision fixture did not raise the body");
                auto tallRecipe = loadJson((tallPath + "/model-import.json").c_str());
                auto fitReport = tallRecipe.at("collision_fit");
                require(std::abs(fitReport.value("target_top", 0.0) - collisionTop(donorHull)) <
                                1e-5 &&
                            fitReport.value("body_top", 0.0) > fitReport.value("target_top", 0.0),
                        "Collision report did not keep the donor height");
            }
            auto exportedModel =
                decodeModel(mod.assetBytes("graphics/vehicles/alf/lod0_livery.bdae", archive));
            auto stockModel =
                decodeModel(im::stockAsset(archive, "graphics/vehicles/alf/lod0_livery.bdae"));
            bool front = false, back = false, electric = false;
            size_t effectVerts = 0, stockEffectVerts = 0;
            for (auto &node : exportedModel.nodes) {
                bool target = node.name == "zone_front" || node.name == "electric" ||
                              node.name == "zone_back";
                if (!target)
                    continue;
                front |= node.name == "zone_front";
                back |= node.name == "zone_back";
                electric |= node.name == "electric";
                require(!node.meshes.empty(), "Effect shell missing");
                for (int mi : node.meshes) {
                    auto &mesh = exportedModel.meshes[mi];
                    effectVerts += mesh.positions.size();
                    require(mesh.stride == 28, "Effect shell stride changed");
                    require(
                        lower(exportedModel.materials[mesh.material].value("name", std::string()))
                                .find("electric") != std::string::npos,
                        "Effect shell lost its material");
                }
            }
            for (auto &node : stockModel.nodes)
                if (node.name == "zone_front" || node.name == "electric" ||
                    node.name == "zone_back")
                    for (int mi : node.meshes)
                        stockEffectVerts += stockModel.meshes[mi].positions.size();
            require(front && back && electric && effectVerts != stockEffectVerts,
                    "Effect shells were not rebuilt");
            {
                auto small = std::find_if(candidates.begin(), candidates.end(),
                                          [](auto &d) { return d.id == "cor"; });
                require(small != candidates.end(),
                        "Missing Corvette donor for authored paint test");
                im::exportModel(archive, source, *small, {}, std::string(argv[3]) + "-authored",
                                "Authored Impala", false, {}, nullptr, "spn");
                ImportedMod authored(std::string(argv[3]) + "-authored", &archive);
                require(authored.cars.count("spn"), "Authored ID assets missing");
                require(hudAtlasFor(authored, archive, "spn") ==
                            im::stockAsset(archive, "graphics/be/hud/car/cor/batchTextures.brres"),
                        "Authored car did not use its donor HUD artwork");
                auto authoredNames = displayNamesFrom(
                    [&](const std::string &p) { return authored.assetBytes(p, archive); });
                addCarNameAliases(authoredNames, authored.originMetadata().mappings());
                require(localized(authoredNames, "car_spn") == "Authored Impala",
                        "Authored car alias missing");
                require(localized(authoredNames, "car_cor") == "Authored Impala",
                        "Authored name was not placed on the donor token");
                require(localized(authoredNames, "car_alf") == "Pulse",
                        "Authored export changed a stock name");
                require(authored.assetBytes("strings/tokens.dat", archive) ==
                            im::stockAsset(archive, "strings/tokens.dat"),
                        "Authored export changed token order");
                for (auto locale : {"de", "fr"}) {
                    auto localizedNames = displayNamesFrom(
                        [&](const std::string &p) { return authored.assetBytes(p, archive); },
                        locale);
                    addCarNameAliases(localizedNames, authored.originMetadata().mappings());
                    require(localized(localizedNames, "car_spn") == "Authored Impala",
                            std::string("Authored locale name missing: ") + locale);
                }
                auto origin = authored.originMetadata();
                require(origin.mappings().at("spn") == "cor", "Authored origin mapping failed");
                auto paintCfg = authored.assetBytes("scripts/config/paint_pc.cfg", archive);
                auto paintTree = cfgValue(Json::parse(Config(paintCfg).json()));
                auto &exportedPacks = paintTree.at("Paints").at("spn");
                require(exportedPacks.size() == 9,
                        "Extra paint slot missing or nine-pack limit ignored");
                for (auto &pack : exportedPacks)
                    require(pack.value("livery", -1) >= 0, "Plain paint wrote a negative livery");
                auto &extra = exportedPacks.back();
                require(extra.value("packName", std::string()) != "corPack1" &&
                            extra.value("livery", 0) == 0 && extra.value("packPrice", 0) == 1,
                        "Extra paint fields failed");
                require(localized(authoredNames, extra.value("packName", std::string())) == "Black",
                        "Extra paint name failed");
                auto authoredAtlas = decodeTextures(authored.assetBytes(
                    "graphics/vehicles/spn/textures/batchtextures.brres", archive));
                bool mask = false;
                for (auto &texture : authoredAtlas)
                    if (texture.name == "carpaint_occspec") {
                        auto image = decodeDDS(texture);
                        require(image.width == 512 && image.height == 512, "Mask size changed");
                        for (size_t i = 0; i < image.pixels.size(); i += 4)
                            require(image.pixels[i] == 255 && image.pixels[i + 1] == 255 &&
                                        image.pixels[i + 2] == 0,
                                    "Paint mask is not neutral");
                        mask = true;
                    }
                require(mask, "Neutral paint mask missing");
                require(authored.assetBytes("scripts/config/paint_pc.luac", archive) !=
                            im::stockAsset(archive, "scripts/config/paint_PC.luac"),
                        "Lua paint table was not extended");
                require(authored.assetBytes("graphics/vehicles/spn/shadow.bdae", archive) !=
                            im::stockAsset(archive, "graphics/vehicles/cor/shadow.bdae"),
                        "Shadow was not fitted");
                require(authored.assetBytes("graphics/vehicles/spn/nodes.bdae", archive) !=
                            im::stockAsset(archive, "graphics/vehicles/cor/nodes.bdae"),
                        "Garage box was not fitted");
                Json rebuildRecipe =
                    loadJson((std::string(argv[3]) + "-authored/model-import.json").c_str());
                rebuildRecipe["options"]["body_height_scale"] = 1.1;
                rebuildRecipe["options"]["body_height_offset"] = 0.05;
                for (auto &part : rebuildRecipe["parts"]) {
                    auto name = part.value("part", std::string());
                    if (name.find("SideChromewheel") != std::string::npos ||
                        name.find("BacksideChromewheel") != std::string::npos)
                        part["role"] = "Wheels (split into four)";
                }
                Json rebuildManifest = {{"authored_id", "spn"},
                                        {"name", "Rebuilt Impala"},
                                        {"source_sha256", rebuildRecipe.at("source_sha256")},
                                        {"import_recipe", rebuildRecipe},
                                        {"donor_id", "cor"},
                                        {"overwrite", 0}};
                auto templatePath = std::string(argv[3]) + "-template";
                writeCarTemplate(fs::u8path(templatePath), rebuildManifest, {});
                auto rebuiltPath = std::string(argv[3]) + "-rebuilt";
                rebuildFromTemplate(archive, loadCarTemplate(fs::u8path(templatePath)),
                                    fs::u8path(argv[2]), fs::u8path(rebuiltPath),
                                    im::Options::Quality::High);
                ImportedMod rebuilt(rebuiltPath, &archive);
                require(rebuilt.cars.count("spn"),
                        "Template rebuild did not create the custom car");
                auto rebuiltModel = decodeModel(
                    rebuilt.assetBytes("graphics/vehicles/spn/lod0_livery.bdae", archive));
                for (auto &node : rebuiltModel.nodes)
                    if (node.name.rfind("wheel_", 0) == 0)
                        for (int mi : node.meshes)
                            require(lower(rebuiltModel.materials[rebuiltModel.meshes[mi].material]
                                              .value("name", std::string()))
                                            .find("chrome") == std::string::npos,
                                    "Old template kept chrome trim on a wheel");
                auto rebuiltRecipeSaved = loadJson((rebuiltPath + "/model-import.json").c_str());
                require(
                    std::abs(rebuiltRecipeSaved.at("options").value("body_height_scale", 0.0) -
                             1.1) < 1e-9 &&
                        std::abs(rebuiltRecipeSaved.at("options").value("body_height_offset", 0.0) -
                                 0.05) < 1e-9,
                    "Template rebuild lost height controls");
                bool rebuiltTrim = false;
                for (auto &part : rebuiltRecipeSaved.at("parts")) {
                    auto name = part.value("part", std::string());
                    if (name.find("SideChromewheel") != std::string::npos ||
                        name.find("BacksideChromewheel") != std::string::npos) {
                        require(part.value("role", std::string()) == "Metal / chrome",
                                "Template rebuild kept wheel-arch trim as a wheel");
                        rebuiltTrim = true;
                    }
                }
                require(rebuiltTrim, "Template rebuild lost the wheel-arch trim parts");
                Json keepRecipe =
                    loadJson((std::string(argv[3]) + "-authored/model-import.json").c_str());
                keepRecipe["options"]["keep_part_colors"] = true;
                Json keepManifest = {{"authored_id", "spn"},
                                     {"name", "Kept Colors"},
                                     {"source_sha256", keepRecipe.at("source_sha256")},
                                     {"import_recipe", keepRecipe},
                                     {"donor_id", "cor"},
                                     {"overwrite", 0}};
                auto keepTemplate = std::string(argv[3]) + "-keep-template";
                writeCarTemplate(fs::u8path(keepTemplate), keepManifest, {});
                auto keepRebuiltPath = std::string(argv[3]) + "-keep-rebuilt";
                rebuildFromTemplate(archive, loadCarTemplate(fs::u8path(keepTemplate)),
                                    fs::u8path(argv[2]), fs::u8path(keepRebuiltPath),
                                    im::Options::Quality::Light);
                ImportedMod keepRebuilt(keepRebuiltPath, &archive);
                require(keepRebuilt.cars.count("spn"),
                        "Part-color template rebuild did not create the car");
                auto keepSaved = loadJson((keepRebuiltPath + "/model-import.json").c_str());
                require(keepSaved.at("options").value("keep_part_colors", false),
                        "Template rebuild lost part-color mode");
                bool keptMaterial = false;
                for (auto &material : keepSaved.at("materials"))
                    if (material.value("name", std::string()).rfind("cor_p", 0) == 0)
                        keptMaterial = true;
                require(keptMaterial, "Template rebuild did not recreate source materials");
                UnlockConfig customUnlocks(authored, archive);
                customUnlocks.ensure("spn");
                require(customUnlocks.supports("spn"), "Custom car unlock slot missing");
                customUnlocks.set("spn", "shop", 4321, "", "");
                auto unlockFiles = customUnlocks.files(false);
                require(unlockFiles.count("assets/scripts/config/unlocks_pc.cfg") &&
                            unlockFiles.count("assets/scripts/config/unlocks_pc.luac") &&
                            !unlockFiles.count("assets/scripts/config/customs_unlocks.txt"),
                        "Unlock config/Lua or manifest policy failed");
                auto unlockedPath = std::string(argv[3]) + "-authored-unlocks";
                authored.exportCopy(unlockedPath, unlockFiles);
                ImportedMod unlocked(unlockedPath, &archive);
                UnlockConfig checkUnlocks(unlocked, archive);
                require(checkUnlocks.supports("spn") &&
                            checkUnlocks.get("spn").value("purchaseUnlock", 0) == 4321,
                        "Custom car unlock did not survive export");
                require(unlocked.assetBytes("scripts/config/unlocks_pc.luac", archive) !=
                            im::stockAsset(archive, "scripts/config/unlocks_PC.luac"),
                        "Custom car unlock Lua not patched");
            }
            {
                auto malibu = std::find_if(candidates.begin(), candidates.end(),
                                           [](auto &d) { return d.id == "mot"; });
                require(malibu != candidates.end(), "Missing Malibu donor for paint mask test");
                std::string maskPath = std::string(argv[3]) + "-mot-mask";
                im::exportModel(archive, source, *malibu, {}, maskPath, "Paint Mask Test");
                ImportedMod maskMod(maskPath, &archive);
                auto maskAtlas = decodeTextures(maskMod.assetBytes(
                    "graphics/vehicles/mot/textures/batchtextures.brres", archive));
                auto maskModel = decodeModel(
                    maskMod.assetBytes("graphics/vehicles/mot/lod0_livery.bdae", archive));
                auto slots = im::paintMaskSlots(maskModel);
                require(!slots.empty(), "Donor has no paint mask slot");
                auto maskRecipe = loadJson((maskPath + "/model-import.json").c_str());
                bool wheelTrimChecked = false;
                for (auto &part : maskRecipe.at("parts")) {
                    auto name = part.value("part", std::string());
                    auto role = part.value("role", std::string());
                    if (name.find("SideChromewheel") != std::string::npos ||
                        name.find("BacksideChromewheel") != std::string::npos) {
                        require(role == "Metal / chrome",
                                "Wheel-arch trim treated as a rolling wheel");
                        wheelTrimChecked = true;
                    }
                    if (name.find("Wheel_LP_wheel_M") != std::string::npos ||
                        name.find("Bolt_LP_wheel_M") != std::string::npos)
                        require(role == "Wheels (split into four)",
                                "Wheel part lost its wheel role");
                }
                require(wheelTrimChecked, "Wheel-arch trim parts missing from report");
                for (auto &node : maskModel.nodes)
                    if (node.name.rfind("wheel_", 0) == 0)
                        for (int mi : node.meshes) {
                            auto material =
                                lower(maskModel.materials[maskModel.meshes[mi].material].value(
                                    "name", std::string()));
                            require(material.find("chrome") == std::string::npos,
                                    "Chrome trim still spins with a wheel");
                        }
                size_t checked = 0;
                for (auto &name : slots) {
                    auto found = std::find_if(maskAtlas.begin(), maskAtlas.end(),
                                              [&](const Texture &t) { return t.name == name; });
                    require(found != maskAtlas.end(),
                            "Body paint mask missing from atlas: " + name);
                    auto image = decodeDDS(*found);
                    require(image.width == 1024 && image.height == 1024,
                            "Malibu mask size not preserved");
                    for (size_t i = 0; i < image.pixels.size(); i += 4)
                        require(image.pixels[i] == 255 && image.pixels[i + 1] == 255 &&
                                    image.pixels[i + 2] == 0,
                                "Malibu paint mask is not neutral");
                    checked++;
                }
                require(checked == 1, "Unexpected paint mask count");
            }
            rejects([&] { im::exportModel(archive, source, *chosen, {}, argv[3], "duplicate"); });
            std::cout << "Export, reimport, name, paint editing and no-overwrite passed; " << passed
                      << " donors converted\n";
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
