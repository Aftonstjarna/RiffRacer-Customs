#pragma once
#include "model_import.hpp"
#include "mod_appearance.hpp"
#include "car_preview.hpp"
#include "error_dialog.hpp"
#include <gtk/gtk.h>
namespace livery {
class ModelImportDialog {
    const Archive &stock_;
    importer::Source source_;
    std::vector<importer::Donor> donors_;
    GtkWidget *dialog_{}, *donor_{}, *mode_{}, *scale_{}, *yaw_{}, *up_{}, *fit_{}, *heightScale_{},
        *heightOffset_{}, *collision_{}, *effects_{}, *neutralMask_{}, *keepColors_{}, *addPaint_{},
        *paintName_{}, *authored_{}, *allLocale_{}, *fitShadow_{}, *quality_{}, *name_{},
        *status_{}, *canvas_{}, *accept_{}, *textures_{}, *simpleBox_{}, *advancedBox_{},
        *advancedToggle_{}, *idInfo_{};
    std::vector<GtkWidget *> roles_;
    std::unique_ptr<Model> preview_;
    std::string previewCar_;
    std::map<std::string, std::array<double, 3>> previewColors_;
    ImportedMod stockMod_;
    ModAppearance appearance_;
    double orbit_ = 2.5;
    bool drag_ = false;
    double mouse_ = 0;
    bool loading_ = false;
    bool authoredEdited_ = false;
    std::set<std::string> stockCarIds_;
    fs::path smokePath_;
    std::string smokeError_;
    int smokeStep_ = 0;
    std::string packageId_ = newPackageId();
    struct MaterialOverride {
        bool importTexture = true;
        std::string templateName;
        unsigned size = 0;
        std::string finish = "default";
    };
    std::map<std::string, MaterialOverride> materialOverrides_;
    bool overwrite() const {
        return gtk_combo_box_get_active(GTK_COMBO_BOX(mode_)) == 0;
    }
    std::string suggestedId() {
        std::string id;
        if (name_) {
            std::string text = gtk_entry_get_text(GTK_ENTRY(name_));
            for (unsigned char c : text)
                if (std::isalnum(c)) {
                    id.push_back(char(std::tolower(c)));
                    if (id.size() == 3)
                        break;
                }
        }
        if (id.size() < 3) {
            id += selected().id;
            id = id.substr(0, 3);
        }
        if (stockCarIds_.count(id) || id == selected().id) {
            for (char c : "abcdefghijklmnopqrstuvwxyz0123456789") {
                auto candidate = id.substr(0, 2) + c;
                if (!stockCarIds_.count(candidate) && candidate != selected().id) {
                    id = candidate;
                    break;
                }
            }
        }
        return id.substr(0, 3);
    }
    std::string authoredId() {
        if (overwrite())
            return selected().id;
        const char *text = authored_ ? gtk_entry_get_text(GTK_ENTRY(authored_)) : "";
        std::string id = text ? text : "";
        return id.empty() ? suggestedId() : id;
    }
    void updateIdInfo() {
        if (!idInfo_)
            return;
        std::string text = overwrite() ? "Replaces " + selected().name + " (" + selected().id +
                                             "). The stock car is changed."
                                       : "Adds a new car with ID " + authoredId() +
                                             ". The stock car is unchanged.";
        gtk_label_set_text(GTK_LABEL(idInfo_), text.c_str());
    }
    void syncAuthored() {
        if (!authored_)
            return;
        bool add = !overwrite();
        gtk_widget_set_sensitive(authored_, add);
        if (!add) {
            loading_ = true;
            gtk_entry_set_text(GTK_ENTRY(authored_), selected().id.c_str());
            loading_ = false;
            authoredEdited_ = false;
        } else if (!authoredEdited_ || !*gtk_entry_get_text(GTK_ENTRY(authored_))) {
            loading_ = true;
            gtk_entry_set_text(GTK_ENTRY(authored_), suggestedId().c_str());
            loading_ = false;
        }
        updateIdInfo();
    }
    void setAdvanced(bool advanced) {
        if (!advancedBox_)
            return;
        gtk_widget_set_no_show_all(advancedBox_, !advanced);
        if (advanced)
            gtk_widget_show_all(advancedBox_);
        else
            gtk_widget_hide(advancedBox_);
    }
    importer::Options::Quality quality() const {
        int index = quality_ ? gtk_combo_box_get_active(GTK_COMBO_BOX(quality_)) : 1;
        return importer::Options::Quality(std::clamp(index, 0, 3));
    }
    importer::Options options() {
        return {
            gtk_spin_button_get_value(GTK_SPIN_BUTTON(scale_)),
            gtk_combo_box_get_active(GTK_COMBO_BOX(yaw_)),
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(up_)) != 0,
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(fit_)) != 0,
            true,
            collision_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(collision_)) != 0 : true,
            effects_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(effects_)) != 0 : true,
            neutralMask_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(neutralMask_)) != 0
                         : true,
            addPaint_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(addPaint_)) != 0 : true,
            paintName_ ? gtk_entry_get_text(GTK_ENTRY(paintName_)) : "Black",
            allLocale_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(allLocale_)) != 0 : true,
            fitShadow_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(fitShadow_)) != 0 : true,
            quality(),
            keepColors_ ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(keepColors_)) != 0 : false,
            heightScale_ ? gtk_spin_button_get_value(GTK_SPIN_BUTTON(heightScale_)) : 1,
            heightOffset_ ? gtk_spin_button_get_value(GTK_SPIN_BUTTON(heightOffset_)) : 0};
    }
    void message(const std::string &s) {
        gtk_label_set_text(GTK_LABEL(status_), s.c_str());
    }
    void error(const std::exception &e) {
        message(e.what());
        showErrorDialog(GTK_WINDOW(dialog_), e.what());
    }
    template <class F> void guard(F f) {
        try {
            f();
        } catch (const std::exception &e) {
            error(e);
        }
    }
    void invalidate() {
        preview_.reset();
        gtk_widget_queue_draw(canvas_);
        message("Settings changed. Preview the conversion first.");
    }
    importer::Plan effectivePlan() {
        auto &donor = selected();
        bool keep = keepColors_ && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(keepColors_));
        auto plan = importer::defaultPlan(source_, donor.id, keep);
        auto names = importer::donorMaterialNames(stock_, donor.id);
        auto resolve = [&](const std::string &list) {
            size_t start = 0;
            while (start <= list.size()) {
                auto end = list.find('|', start);
                auto candidate =
                    list.substr(start, end == std::string::npos ? std::string::npos : end - start);
                start = end == std::string::npos ? list.size() + 1 : end + 1;
                auto wanted = lower(candidate);
                for (auto &name : names) {
                    auto available = lower(name);
                    if (available == wanted || available.rfind(wanted + "_", 0) == 0 ||
                        available.rfind(wanted, 0) == 0)
                        return candidate;
                }
            }
            return std::string();
        };
        for (auto &binding : plan.materials) {
            if (binding.templateMaterial.find('|') != std::string::npos) {
                auto resolved = resolve(binding.templateMaterial);
                if (!resolved.empty())
                    binding.templateMaterial = resolved;
            }
            auto it = materialOverrides_.find(binding.category);
            if (it == materialOverrides_.end())
                continue;
            binding.importTexture = it->second.importTexture;
            if (it->second.size)
                binding.size = it->second.size;
            binding.finish = it->second.finish;
            if (!it->second.templateName.empty() &&
                std::find(names.begin(), names.end(), it->second.templateName) != names.end())
                binding.templateMaterial = it->second.templateName;
        }
        for (auto &binding : plan.materials)
            binding.size = importer::qualityTextureSize(binding.size, binding.category, quality());
        return plan;
    }
    static const char *categoryLabel(const std::string &category) {
        if (category.rfind("source:", 0) == 0) {
            auto p = category.find(':', 7);
            return p == std::string::npos ? category.c_str() : category.c_str() + p + 1;
        }
        if (category == "wheel")
            return "Wheel rims";
        if (category == "chrome")
            return "Chrome";
        if (category == "front")
            return "Front chrome";
        if (category == "interior")
            return "Interior";
        if (category == "grille")
            return "Grille";
        if (category == "headlight")
            return "Headlights";
        return category.c_str();
    }
    void refreshTextures() {
        if (!textures_)
            return;
        std::string text;
        try {
            auto plan = effectivePlan();
            if (plan.materials.empty())
                text = "No source base-color textures selected; native donor textures are used.";
            else {
                text = "Imported textures (native DXT atlases with mips):";
                for (auto &m : plan.materials) {
                    text += "\n• " + m.texture + " — ";
                    if (m.importTexture)
                        text += std::to_string(m.size) + " px, ";
                    text += m.templateMaterial + " material";
                    if (m.finish != "default" && !m.finish.empty())
                        text += " (" + m.finish + ")";
                }
                text +=
                    keepColors_ && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(keepColors_))
                        ? "\nSource materials replace the native body, glass and tyre materials."
                        : "\nBody paint, glass and tyre materials remain native.";
            }
        } catch (const std::exception &e) {
            text = e.what();
        }
        gtk_label_set_text(GTK_LABEL(textures_), text.c_str());
    }
    void openMaterials() {
        try {
            auto base = effectivePlan();
            if (base.materials.empty()) {
                message("This model has no importable base-color materials.");
                return;
            }
            auto names = importer::donorMaterialNames(stock_, selected().id);
            auto *dialog = gtk_dialog_new_with_buttons(
                "Imported materials", GTK_WINDOW(dialog_), GTK_DIALOG_MODAL, "Cancel",
                GTK_RESPONSE_CANCEL, "Apply", GTK_RESPONSE_ACCEPT, nullptr);
            gtk_window_set_default_size(GTK_WINDOW(dialog_), 560, 520);
            auto *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
            gtk_container_set_border_width(GTK_CONTAINER(content), 10);
            auto *heading = gtk_label_new("Choose a native template, texture size and finish for "
                                          "each imported source material.");
            gtk_label_set_line_wrap(GTK_LABEL(heading), true);
            gtk_label_set_xalign(GTK_LABEL(heading), 0);
            gtk_box_pack_start(GTK_BOX(content), heading, false, false, 6);
            auto *scroll = gtk_scrolled_window_new(nullptr, nullptr);
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC,
                                           GTK_POLICY_AUTOMATIC);
            gtk_widget_set_size_request(scroll, 540, 400);
            gtk_box_pack_start(GTK_BOX(content), scroll, true, true, 0);
            auto *rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
            gtk_container_set_border_width(GTK_CONTAINER(rows), 6);
            gtk_container_add(GTK_CONTAINER(scroll), rows);
            struct Row {
                std::string category;
                GtkWidget *import, *templ, *size, *finish;
            };
            std::vector<Row> widgets;
            for (auto &binding : base.materials) {
                auto *frame = gtk_frame_new(categoryLabel(binding.category));
                gtk_box_pack_start(GTK_BOX(rows), frame, false, false, 0);
                auto *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
                gtk_container_set_border_width(GTK_CONTAINER(inner), 8);
                gtk_container_add(GTK_CONTAINER(frame), inner);
                auto *caption = gtk_label_new(
                    (binding.solid ? "Solid source color • texture " + binding.texture
                                   : "Texture " + binding.texture + " • source image " +
                                         std::to_string(binding.image + 1))
                        .c_str());
                gtk_label_set_xalign(GTK_LABEL(caption), 0);
                gtk_box_pack_start(GTK_BOX(inner), caption, false, false, 0);
                auto *import = gtk_check_button_new_with_label("Import base-color texture");
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(import), binding.importTexture);
                gtk_box_pack_start(GTK_BOX(inner), import, false, false, 0);
                auto *grid = gtk_grid_new();
                gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
                gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
                gtk_box_pack_start(GTK_BOX(inner), grid, false, false, 0);
                auto *templateLabel = gtk_label_new("Material template");
                gtk_label_set_xalign(GTK_LABEL(templateLabel), 0);
                gtk_grid_attach(GTK_GRID(grid), templateLabel, 0, 0, 1, 1);
                auto *templ = gtk_combo_box_text_new();
                std::string autoLabel = binding.templateMaterial.empty()
                                            ? "Auto — no matching template"
                                            : "Auto — " + binding.templateMaterial;
                gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(templ), "", autoLabel.c_str());
                for (auto &name : names)
                    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(templ), name.c_str(),
                                              name.c_str());
                if (!binding.templateMaterial.empty() &&
                    std::find(names.begin(), names.end(), binding.templateMaterial) != names.end())
                    gtk_combo_box_set_active_id(GTK_COMBO_BOX(templ),
                                                binding.templateMaterial.c_str());
                else
                    gtk_combo_box_set_active(GTK_COMBO_BOX(templ), 0);
                gtk_widget_set_hexpand(templ, true);
                gtk_grid_attach(GTK_GRID(grid), templ, 1, 0, 1, 1);
                auto *sizeLabel = gtk_label_new("Texture size");
                gtk_label_set_xalign(GTK_LABEL(sizeLabel), 0);
                gtk_grid_attach(GTK_GRID(grid), sizeLabel, 0, 1, 1, 1);
                auto *size = gtk_combo_box_text_new();
                gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(size), "256", "256 px");
                gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(size), "512", "512 px");
                gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(size), "1024", "1024 px");
                gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(size), "2048", "2048 px");
                gtk_combo_box_set_active_id(GTK_COMBO_BOX(size),
                                            std::to_string(binding.size).c_str());
                gtk_grid_attach(GTK_GRID(grid), size, 1, 1, 1, 1);
                auto *finishLabel = gtk_label_new("Finish");
                gtk_label_set_xalign(GTK_LABEL(finishLabel), 0);
                gtk_grid_attach(GTK_GRID(grid), finishLabel, 0, 2, 1, 1);
                auto *finish = gtk_combo_box_text_new();
                for (auto item : std::vector<std::pair<const char *, const char *>>{
                         {"default", "Template default"},
                         {"matte", "Matte"},
                         {"satin", "Satin"},
                         {"glossy", "Glossy"},
                         {"chrome", "Chrome"}})
                    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(finish), item.first, item.second);
                gtk_combo_box_set_active_id(GTK_COMBO_BOX(finish), binding.finish.empty()
                                                                       ? "default"
                                                                       : binding.finish.c_str());
                gtk_grid_attach(GTK_GRID(grid), finish, 1, 2, 1, 1);
                widgets.push_back({binding.category, import, templ, size, finish});
            }
            gtk_widget_show_all(dialog);
            if (auto *adjustment = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll)))
                gtk_adjustment_set_value(adjustment, 0);
            if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
                materialOverrides_.clear();
                for (auto &row : widgets) {
                    MaterialOverride value;
                    value.importTexture =
                        gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(row.import));
                    const char *templ = gtk_combo_box_get_active_id(GTK_COMBO_BOX(row.templ));
                    if (templ)
                        value.templateName = templ;
                    const char *size = gtk_combo_box_get_active_id(GTK_COMBO_BOX(row.size));
                    if (size)
                        value.size = unsigned(std::stoul(size));
                    const char *finish = gtk_combo_box_get_active_id(GTK_COMBO_BOX(row.finish));
                    if (finish)
                        value.finish = finish;
                    materialOverrides_[row.category] = value;
                }
                refreshTextures();
                message("Material plan updated. Preview and import to apply it.");
            }
            gtk_widget_destroy(dialog);
        } catch (const std::exception &e) {
            error(e);
        }
    }
    void rank() {
        auto size = importer::orientedSize(source_, options());
        auto candidates = importer::donors(stock_, size);
        donors_ = std::move(candidates);
        loading_ = true;
        gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(donor_));
        for (auto &d : donors_) {
            char text[256];
            std::snprintf(text, sizeof(text), "%s — %.0f%% width difference", d.name.c_str(),
                          d.widthError * 100);
            gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(donor_), d.id.c_str(), text);
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(donor_), 0);
        loading_ = false;
        syncAuthored();
        refreshTextures();
        invalidate();
        message("Supported donor suggested by width at source scale. You can choose any candidate. "
                "Fit will resize the model to the chosen donor.");
    }
    const importer::Donor &selected() {
        int i = gtk_combo_box_get_active(GTK_COMBO_BOX(donor_));
        require(i >= 0 && size_t(i) < donors_.size(), "Select a donor");
        return donors_[i];
    }
    void preview() {
        for (size_t i = 0; i < roles_.size(); i++)
            source_.parts[i].role = gtk_combo_box_get_active(GTK_COMBO_BOX(roles_[i]));
        auto &d = selected();
        auto plan = effectivePlan();
        auto result = importer::convert(
            source_,
            importer::stockAsset(stock_, "graphics/vehicles/" + d.id + "/lod0_livery.bdae"),
            options(), plan);
        previewColors_.clear();
        auto srgb = [](double c) {
            return c <= .0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - .055;
        };
        for (auto &binding : plan.materials) {
            std::array<double, 3> c{1, 1, 1};
            if (binding.solid)
                c = {srgb(binding.color[0]), srgb(binding.color[1]), srgb(binding.color[2])};
            else if (binding.image >= 0)
                try {
                    auto image = textures::decodePNG(source_.images.at(binding.image));
                    double r = 0, g = 0, b = 0, w = 0;
                    for (size_t i = 0; i < image.pixels.size(); i += 4) {
                        double a = image.pixels[i + 3] / 255.;
                        r += image.pixels[i] / 255. * a;
                        g += image.pixels[i + 1] / 255. * a;
                        b += image.pixels[i + 2] / 255. * a;
                        w += a;
                    }
                    if (w > 0)
                        c = {r / w, g / w, b / w};
                } catch (...) {
                }
            previewColors_[lower(binding.name)] = c;
        }
        preview_ = std::make_unique<Model>(decodeModel(result.model));
        previewCar_ = d.id;
        gtk_widget_set_sensitive(accept_, true);
        gtk_widget_queue_draw(canvas_);
        auto dimensions = importer::dimensions(*preview_);
        char text[512];
        std::snprintf(
            text, sizeof(text),
            "Validated conversion: %zu triangles • width %.2f, height %.2f, length %.2f. %s %s. "
            "Collision, handling and effects remain from the donor; check them in game.",
            result.report.at("output_triangles").get<size_t>(), dimensions[0], dimensions[1],
            dimensions[2], overwrite() ? "Replaces" : "Adds a new car based on", d.name.c_str());
        message(text);
    }

  public:
    ModelImportDialog(const Archive &s, const fs::path &file)
        : stock_(s), source_(importer::readGLBFile(file)), stockMod_({}, &s),
          appearance_(stockMod_, s, displayNamesFrom([&](const std::string &p) {
                          return importer::stockAsset(s, p);
                      })) {
        auto names =
            displayNamesFrom([&](const std::string &p) { return importer::stockAsset(s, p); });
        for (const auto &entry : names)
            if (entry.first.rfind("car_", 0) == 0)
                stockCarIds_.insert(entry.first.substr(4));
    }
    fs::path run(GtkWindow *parent, const fs::path &smoke = {}) {
        smokePath_ = smoke;
        dialog_ = gtk_dialog_new_with_buttons("Import model", parent, GTK_DIALOG_MODAL, "Cancel",
                                              GTK_RESPONSE_CANCEL, "Import and edit",
                                              GTK_RESPONSE_ACCEPT, nullptr);
        gtk_window_set_default_size(GTK_WINDOW(dialog_), 1100, 780);
        accept_ = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog_), GTK_RESPONSE_ACCEPT);
        auto *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog_));
        gtk_container_set_border_width(GTK_CONTAINER(content), 12);
        auto *summary =
            gtk_label_new((std::to_string(source_.parts.size()) + " parts • " +
                           std::to_string(source_.triangles) + " triangles • " +
                           std::to_string(source_.textures) +
                           " source textures\nBase-color textures are converted to native DXT "
                           "atlases. Body paint, glass and tyres keep native materials. Animations "
                           "are ignored; the default node pose is imported.")
                              .c_str());
        gtk_label_set_line_wrap(GTK_LABEL(summary), true);
        gtk_box_pack_start(GTK_BOX(content), summary, false, false, 4);
        auto *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
        gtk_box_pack_start(GTK_BOX(content), paned, true, true, 4);
        auto *scroll = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER,
                                       GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(scroll), false);
        gtk_widget_set_size_request(scroll, 360, 200);
        gtk_paned_pack1(GTK_PANED(paned), scroll, false, false);
        auto *controls = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_add(GTK_CONTAINER(scroll), controls);
        simpleBox_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        advancedBox_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_set_no_show_all(advancedBox_, true);
        gtk_box_pack_start(GTK_BOX(controls), simpleBox_, false, false, 0);
        gtk_box_pack_start(GTK_BOX(controls), advancedBox_, false, false, 0);
        auto addTo = [&](GtkWidget *box, const char *label, GtkWidget *w) {
            auto *l = gtk_label_new(label);
            gtk_label_set_xalign(GTK_LABEL(l), 0);
            gtk_label_set_line_wrap(GTK_LABEL(l), true);
            gtk_label_set_max_width_chars(GTK_LABEL(l), 32);
            gtk_box_pack_start(GTK_BOX(box), l, false, false, 0);
            gtk_box_pack_start(GTK_BOX(box), w, false, false, 0);
        };
        name_ = gtk_entry_new();
        gtk_entry_set_max_length(GTK_ENTRY(name_), 80);
        gtk_entry_set_text(GTK_ENTRY(name_),
                           source_.title.empty() ? "Imported car" : source_.title.c_str());
        addTo(simpleBox_, "In-game car name", name_);
        g_signal_connect(name_, "changed", G_CALLBACK(+[](GtkEntry *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             if (!a.authoredEdited_ && !a.overwrite())
                                 a.syncAuthored();
                             else
                                 a.updateIdInfo();
                             a.invalidate();
                         }),
                         this);
        donor_ = gtk_combo_box_text_new();
        auto *cells = gtk_cell_layout_get_cells(GTK_CELL_LAYOUT(donor_));
        for (auto *cell = cells; cell; cell = cell->next)
            g_object_set(G_OBJECT(cell->data), "ellipsize", PANGO_ELLIPSIZE_END, "width-chars", 30,
                         nullptr);
        g_list_free(cells);
        addTo(simpleBox_, "Donor car", donor_);
        gtk_widget_set_tooltip_text(donor_,
                                    "Suggested by collision width; any candidate can be chosen.");
        g_signal_connect(donor_, "changed", G_CALLBACK(+[](GtkComboBox *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             if (a.loading_)
                                 return;
                             a.refreshTextures();
                             a.updateIdInfo();
                             a.invalidate();
                         }),
                         this);
        mode_ = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode_), "Replace donor car");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode_), "Add as a new car");
        gtk_combo_box_set_active(GTK_COMBO_BOX(mode_), 1);
        addTo(simpleBox_, "Export mode", mode_);
        gtk_widget_set_tooltip_text(mode_, "Adds a car without changing the stock car.");
        g_signal_connect(mode_, "changed", G_CALLBACK(+[](GtkComboBox *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             a.syncAuthored();
                             a.invalidate();
                         }),
                         this);
        idInfo_ = gtk_label_new("");
        gtk_label_set_line_wrap(GTK_LABEL(idInfo_), true);
        gtk_label_set_max_width_chars(GTK_LABEL(idInfo_), 32);
        gtk_label_set_xalign(GTK_LABEL(idInfo_), 0);
        gtk_box_pack_start(GTK_BOX(simpleBox_), idInfo_, false, false, 0);
        quality_ = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(quality_), "Light (fast, lower detail)");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(quality_),
                                       "Vanilla-matched (recommended)");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(quality_), "High detail");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(quality_), "Full source detail");
        gtk_combo_box_set_active(GTK_COMBO_BOX(quality_), 1);
        addTo(simpleBox_, "Detail level", quality_);
        g_signal_connect(quality_, "changed", G_CALLBACK(+[](GtkComboBox *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             if (!a.textures_)
                                 return;
                             a.refreshTextures();
                             a.invalidate();
                         }),
                         this);
        addPaint_ = gtk_check_button_new_with_label("Add imported-body paint");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(addPaint_), true);
        gtk_box_pack_start(GTK_BOX(simpleBox_), addPaint_, false, false, 0);
        auto *addPaintNote = gtk_label_new(
            "Enabled by default. Adds a decal-free paint using the imported body color. If the "
            "donor already has nine paints, it replaces the default paint instead.");
        gtk_label_set_line_wrap(GTK_LABEL(addPaintNote), true);
        gtk_label_set_max_width_chars(GTK_LABEL(addPaintNote), 32);
        gtk_box_pack_start(GTK_BOX(simpleBox_), addPaintNote, false, false, 0);
        paintName_ = gtk_entry_new();
        gtk_entry_set_text(GTK_ENTRY(paintName_), "Black");
        gtk_entry_set_max_length(GTK_ENTRY(paintName_), 60);
        addTo(advancedBox_, "Imported-body paint name", paintName_);
        gtk_widget_set_sensitive(paintName_,
                                 gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(addPaint_)));
        g_signal_connect(addPaint_, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             gtk_widget_set_sensitive(a.paintName_,
                                                      gtk_toggle_button_get_active(b));
                             a.invalidate();
                         }),
                         this);
        auto *simpleNote = gtk_label_new(
            "Parts are mapped automatically. The model is fitted to the donor by default; open "
            "Advanced options to review part roles, fitting, materials, imported part colors or "
            "the car ID. Importing opens an unsaved working copy; nothing is written to your mods "
            "folder until you use Export mod.");
        gtk_label_set_line_wrap(GTK_LABEL(simpleNote), true);
        gtk_label_set_max_width_chars(GTK_LABEL(simpleNote), 32);
        gtk_box_pack_start(GTK_BOX(simpleBox_), simpleNote, false, false, 0);
        advancedToggle_ = gtk_check_button_new_with_label("Show advanced options");
        gtk_box_pack_start(GTK_BOX(simpleBox_), advancedToggle_, false, false, 0);
        g_signal_connect(
            advancedToggle_, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer p) {
                static_cast<ModelImportDialog *>(p)->setAdvanced(gtk_toggle_button_get_active(b));
            }),
            this);
        scale_ = gtk_spin_button_new_with_range(.0001, 10000, .01);
        gtk_spin_button_set_digits(GTK_SPIN_BUTTON(scale_), 4);
        auto initialDonors = importer::donors(stock_, source_.bounds.size());
        std::vector<double> lengths;
        for (auto &d : initialDonors)
            lengths.push_back(d.visual[2]);
        require(!lengths.empty() && source_.bounds.size()[2] > 1e-8, "Model has no usable length");
        std::sort(lengths.begin(), lengths.end());
        gtk_spin_button_set_value(
            GTK_SPIN_BUTTON(scale_),
            std::clamp(lengths[lengths.size() / 2] / source_.bounds.size()[2], .0001, 10000.));
        addTo(advancedBox_, "Source scale (initially fitted to typical car length)", scale_);
        yaw_ = gtk_combo_box_text_new();
        for (auto *t : {"Forward +Z (0°)", "Turn 90°", "Turn 180°", "Turn 270°"})
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(yaw_), t);
        gtk_combo_box_set_active(GTK_COMBO_BOX(yaw_), 0);
        addTo(advancedBox_, "Orientation", yaw_);
        up_ = gtk_check_button_new_with_label("Source uses Z-up");
        gtk_box_pack_start(GTK_BOX(advancedBox_), up_, false, false, 0);
        gtk_widget_set_tooltip_text(up_, "glTF normally uses Y-up.");
        auto *rankButton = gtk_button_new_with_label("Suggest donor by width");
        gtk_box_pack_start(GTK_BOX(advancedBox_), rankButton, false, false, 0);
        authored_ = gtk_entry_new();
        gtk_entry_set_max_length(GTK_ENTRY(authored_), 3);
        addTo(advancedBox_, "Authored car ID", authored_);
        g_signal_connect(authored_, "changed", G_CALLBACK(+[](GtkEntry *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             if (a.loading_)
                                 return;
                             a.authoredEdited_ = true;
                             a.updateIdInfo();
                             a.invalidate();
                         }),
                         this);
        fit_ = gtk_check_button_new_with_label("Fit to donor");
        gtk_label_set_line_wrap(GTK_LABEL(gtk_bin_get_child(GTK_BIN(fit_))), true);
        gtk_label_set_max_width_chars(GTK_LABEL(gtk_bin_get_child(GTK_BIN(fit_))), 32);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fit_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), fit_, false, false, 0);
        gtk_widget_set_tooltip_text(fit_,
                                    "Uses wheelbase and track, or body length without wheels.");
        heightScale_ = gtk_spin_button_new_with_range(.5, 1.5, .01);
        gtk_spin_button_set_digits(GTK_SPIN_BUTTON(heightScale_), 2);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(heightScale_), 1);
        addTo(advancedBox_, "Body height scale", heightScale_);
        gtk_widget_set_tooltip_text(heightScale_,
                                    "Stretches the body vertically; wheels keep their shape.");
        heightOffset_ = gtk_spin_button_new_with_range(-1, 1, .01);
        gtk_spin_button_set_digits(GTK_SPIN_BUTTON(heightOffset_), 2);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(heightOffset_), 0);
        addTo(advancedBox_, "Body height offset (m)", heightOffset_);
        gtk_widget_set_tooltip_text(heightOffset_, "Raises or lowers the body over the wheels.");
        collision_ = gtk_check_button_new_with_label("Fit collision hull");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(collision_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), collision_, false, false, 0);
        gtk_widget_set_tooltip_text(
            collision_, "Fits hull width and length to the body; height stays donor-sized.");
        effects_ = gtk_check_button_new_with_label("Rebuild effect shells");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(effects_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), effects_, false, false, 0);
        gtk_widget_set_tooltip_text(effects_, "Builds shells from the imported body.");
        neutralMask_ = gtk_check_button_new_with_label("Neutral body paint mask");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(neutralMask_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), neutralMask_, false, false, 0);
        gtk_widget_set_tooltip_text(neutralMask_,
                                    "Replaces the donor mask with a neutral texture.");
        keepColors_ = gtk_check_button_new_with_label("Keep imported part colors");
        gtk_box_pack_start(GTK_BOX(advancedBox_), keepColors_, false, false, 0);
        gtk_widget_set_tooltip_text(keepColors_, "Creates one material per source material; car "
                                                 "paint and livery do not affect those parts.");
        g_signal_connect(keepColors_, "toggled", G_CALLBACK(+[](GtkToggleButton *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             a.materialOverrides_.clear();
                             a.invalidate();
                         }),
                         this);
        allLocale_ = gtk_check_button_new_with_label("Apply names to all languages");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(allLocale_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), allLocale_, false, false, 0);
        fitShadow_ = gtk_check_button_new_with_label("Fit shadow and garage box");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fitShadow_), true);
        gtk_box_pack_start(GTK_BOX(advancedBox_), fitShadow_, false, false, 0);
        auto *note = gtk_label_new(
            "Turn Fit off to retain source scale. Wheel roles must cover all four corners. If no "
            "wheels are assigned, donor wheels are retained. Review every role below.");
        gtk_label_set_line_wrap(GTK_LABEL(note), true);
        gtk_label_set_max_width_chars(GTK_LABEL(note), 32);
        gtk_box_pack_start(GTK_BOX(advancedBox_), note, false, false, 0);
        textures_ = gtk_label_new("");
        gtk_label_set_line_wrap(GTK_LABEL(textures_), true);
        gtk_label_set_max_width_chars(GTK_LABEL(textures_), 32);
        gtk_label_set_xalign(GTK_LABEL(textures_), 0);
        gtk_box_pack_start(GTK_BOX(advancedBox_), textures_, false, false, 0);
        auto *materialButton = gtk_button_new_with_label("Materials…");
        gtk_box_pack_start(GTK_BOX(advancedBox_), materialButton, false, false, 0);
        g_signal_connect(materialButton, "clicked", G_CALLBACK(+[](GtkButton *, gpointer p) {
                             static_cast<ModelImportDialog *>(p)->openMaterials();
                         }),
                         this);
        auto *rolesExpander = gtk_expander_new(
            ("Review part roles (" + std::to_string(source_.parts.size()) + ")").c_str());
        gtk_expander_set_expanded(GTK_EXPANDER(rolesExpander), false);
        auto *rolesBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_container_set_border_width(GTK_CONTAINER(rolesBox), 6);
        gtk_container_add(GTK_CONTAINER(rolesExpander), rolesBox);
        gtk_box_pack_start(GTK_BOX(advancedBox_), rolesExpander, false, false, 0);
        for (auto &p : source_.parts) {
            auto *combo = gtk_combo_box_text_new();
            for (int i = 0; i <= importer::Ignore; i++)
                gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), importer::roleName(i));
            gtk_combo_box_set_active(GTK_COMBO_BOX(combo), p.role);
            auto label = p.name + "\n" + p.material;
            auto *l = gtk_label_new(label.c_str());
            gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
            gtk_label_set_max_width_chars(GTK_LABEL(l), 40);
            gtk_widget_set_tooltip_text(l, label.c_str());
            gtk_label_set_xalign(GTK_LABEL(l), 0);
            gtk_box_pack_start(GTK_BOX(rolesBox), l, false, false, 0);
            gtk_box_pack_start(GTK_BOX(rolesBox), combo, false, false, 0);
            roles_.push_back(combo);
            g_signal_connect(combo, "changed", G_CALLBACK(+[](GtkComboBox *, gpointer p) {
                                 static_cast<ModelImportDialog *>(p)->invalidate();
                             }),
                             this);
        }
        auto *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_paned_pack2(GTK_PANED(paned), right, true, false);
        canvas_ = gtk_drawing_area_new();
        gtk_widget_set_size_request(canvas_, 400, 300);
        gtk_widget_add_events(canvas_, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                                           GDK_POINTER_MOTION_MASK);
        gtk_box_pack_start(GTK_BOX(right), canvas_, true, true, 0);
        auto *previewButton = gtk_button_new_with_label("Preview conversion");
        gtk_box_pack_start(GTK_BOX(right), previewButton, false, false, 0);
        gtk_widget_set_tooltip_text(previewButton, "Drag the preview to rotate.");
        status_ = gtk_label_new("");
        gtk_label_set_line_wrap(GTK_LABEL(status_), true);
        gtk_label_set_selectable(GTK_LABEL(status_), true);
        gtk_label_set_max_width_chars(GTK_LABEL(status_), 100);
        gtk_box_pack_start(GTK_BOX(content), status_, false, false, 6);
        g_signal_connect(
            canvas_, "draw", G_CALLBACK(+[](GtkWidget *w, cairo_t *cr, gpointer p) -> gboolean {
                auto &a = *static_cast<ModelImportDialog *>(p);
                cairo_set_source_rgb(cr, .06, .07, .09);
                cairo_paint(cr);
                if (a.preview_)
                    drawCar(cr, *a.preview_, *a.appearance_.colors,
                            a.appearance_.selection(a.previewCar_, 0),
                            gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w),
                            a.orbit_, 1, nullptr, nullptr, -1, .30, nullptr, 0, 0, nullptr, nullptr,
                            nullptr, &a.previewColors_);
                return true;
            }),
            this);
        g_signal_connect(canvas_, "button-press-event",
                         G_CALLBACK(+[](GtkWidget *, GdkEventButton *e, gpointer p) -> gboolean {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             a.drag_ = true;
                             a.mouse_ = e->x;
                             return true;
                         }),
                         this);
        g_signal_connect(canvas_, "button-release-event",
                         G_CALLBACK(+[](GtkWidget *, GdkEventButton *, gpointer p) -> gboolean {
                             static_cast<ModelImportDialog *>(p)->drag_ = false;
                             return true;
                         }),
                         this);
        g_signal_connect(canvas_, "motion-notify-event",
                         G_CALLBACK(+[](GtkWidget *w, GdkEventMotion *e, gpointer p) -> gboolean {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             if (a.drag_) {
                                 a.orbit_ += (e->x - a.mouse_) * .01;
                                 a.mouse_ = e->x;
                                 gtk_widget_queue_draw(w);
                             }
                             return true;
                         }),
                         this);
        g_signal_connect(previewButton, "clicked", G_CALLBACK(+[](GtkButton *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             a.guard([&] { a.preview(); });
                         }),
                         this);
        g_signal_connect(rankButton, "clicked", G_CALLBACK(+[](GtkButton *, gpointer p) {
                             auto &a = *static_cast<ModelImportDialog *>(p);
                             a.guard([&] {
                                 for (size_t i = 0; i < a.roles_.size(); i++)
                                     a.source_.parts[i].role =
                                         gtk_combo_box_get_active(GTK_COMBO_BOX(a.roles_[i]));
                                 a.rank();
                             });
                         }),
                         this);
        for (auto *w : {scale_, heightScale_, heightOffset_})
            g_signal_connect(w, "value-changed", G_CALLBACK(+[](GtkSpinButton *, gpointer p) {
                                 static_cast<ModelImportDialog *>(p)->invalidate();
                             }),
                             this);
        for (auto *w : {yaw_, donor_, mode_})
            g_signal_connect(w, "changed", G_CALLBACK(+[](GtkComboBox *, gpointer p) {
                                 auto &a = *static_cast<ModelImportDialog *>(p);
                                 if (!a.loading_)
                                     a.invalidate();
                             }),
                             this);
        for (auto *w : {up_, fit_})
            g_signal_connect(w, "toggled", G_CALLBACK(+[](GtkToggleButton *, gpointer p) {
                                 static_cast<ModelImportDialog *>(p)->invalidate();
                             }),
                             this);
        fs::path result;
        try {
            rank();
            setAdvanced(false);
            gtk_widget_show_all(dialog_);
            if (!smokePath_.empty())
                g_timeout_add(
                    150,
                    +[](gpointer p) -> gboolean {
                        auto &a = *static_cast<ModelImportDialog *>(p);
                        try {
                            if (a.smokeStep_++ == 0) {
                                require(!a.overwrite(),
                                        "Importer must default to adding a new car");
                                require(
                                    gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(a.addPaint_)),
                                    "Imported-body paint must be on by default");
                                require(gtk_widget_get_sensitive(a.accept_) && !a.preview_,
                                        "Create is not one-step ready");
                                require(!gtk_widget_get_visible(a.advancedBox_),
                                        "Advanced options visible in simple mode");
                                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(a.advancedToggle_),
                                                             true);
                                require(gtk_widget_get_visible(a.advancedBox_),
                                        "Advanced options did not open");
                                for (int wait = 0; wait < 30; wait++) {
                                    while (gtk_events_pending())
                                        gtk_main_iteration();
                                    g_usleep(1000);
                                }
                                auto *window = gdk_pixbuf_get_from_window(
                                    gtk_widget_get_window(a.dialog_), 0, 0,
                                    gdk_window_get_width(gtk_widget_get_window(a.dialog_)),
                                    gdk_window_get_height(gtk_widget_get_window(a.dialog_)));
                                if (window) {
                                    gdk_pixbuf_save(
                                        window, (a.smokePath_.u8string() + "-advanced.png").c_str(),
                                        "png", nullptr, nullptr);
                                    g_object_unref(window);
                                }
                                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(a.advancedToggle_),
                                                             false);
                                require(!gtk_widget_get_visible(a.advancedBox_),
                                        "Advanced options did not close");
                                gtk_entry_set_text(GTK_ENTRY(a.authored_), "spn");
                                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(a.keepColors_),
                                                             true);
                                require(
                                    gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(a.keepColors_)),
                                    "Keep imported part colors did not toggle");
                                a.preview();
                                require(a.preview_ && gtk_widget_get_sensitive(a.accept_),
                                        "Preview did not enable conversion");
                                require(!a.previewColors_.empty(),
                                        "Keep imported part colors produced no preview");
                                double initial =
                                    gtk_spin_button_get_value(GTK_SPIN_BUTTON(a.scale_));
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.scale_), initial * 1.1);
                                require(!a.preview_, "Stale conversion remained cached");
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.scale_), initial);
                                double initialHeightScale =
                                    gtk_spin_button_get_value(GTK_SPIN_BUTTON(a.heightScale_));
                                double initialHeightOffset =
                                    gtk_spin_button_get_value(GTK_SPIN_BUTTON(a.heightOffset_));
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.heightScale_),
                                                          initialHeightScale * 1.1);
                                require(!a.preview_,
                                        "Body height scale did not invalidate the conversion");
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.heightScale_),
                                                          initialHeightScale);
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.heightOffset_),
                                                          initialHeightOffset + .05);
                                require(!a.preview_,
                                        "Body height offset did not invalidate the conversion");
                                gtk_spin_button_set_value(GTK_SPIN_BUTTON(a.heightOffset_),
                                                          initialHeightOffset);
                                a.preview();
                                g_timeout_add(
                                    250,
                                    +[](gpointer p) -> gboolean {
                                        auto &a = *static_cast<ModelImportDialog *>(p);
                                        GList *windows = gtk_window_list_toplevels();
                                        for (GList *w = windows; w; w = w->next)
                                            if (const char *title =
                                                    gtk_window_get_title(GTK_WINDOW(w->data)))
                                                if (std::string(title) == "Imported materials") {
                                                    auto *window =
                                                        gtk_widget_get_window(GTK_WIDGET(w->data));
                                                    if (window) {
                                                        auto *image = gdk_pixbuf_get_from_window(
                                                            window, 0, 0,
                                                            gdk_window_get_width(window),
                                                            gdk_window_get_height(window));
                                                        if (image) {
                                                            gdk_pixbuf_save(
                                                                image,
                                                                (a.smokePath_.u8string() +
                                                                 "-materials.png")
                                                                    .c_str(),
                                                                "png", nullptr, nullptr);
                                                            g_object_unref(image);
                                                        }
                                                    }
                                                    gtk_dialog_response(GTK_DIALOG(w->data),
                                                                        GTK_RESPONSE_ACCEPT);
                                                    break;
                                                }
                                        g_list_free(windows);
                                        return G_SOURCE_REMOVE;
                                    },
                                    p);
                                a.openMaterials();
                                require(a.materialOverrides_.size() >= 4,
                                        "Materials dialog did not apply settings");
                                auto plan = a.effectivePlan();
                                importer::exportModel(a.stock_, a.source_, a.selected(),
                                                      a.options(), a.smokePath_,
                                                      "Imported model test", a.overwrite(),
                                                      a.packageId_, &plan, a.authoredId());
                                ImportedMod check(a.smokePath_, &a.stock_);
                                require(check.cars.count("spn"),
                                        "Converted mod did not reimport its authored ID");
                                auto origin = check.originMetadata();
                                require(!origin.overwrite() && origin.packageId() == a.packageId_,
                                        "Converted mod lost add mode or stable package ID");
                                require(origin.mappings().at("spn") == a.selected().id,
                                        "Converted mod lost donor mapping");
                                auto paintCfg =
                                    check.assetBytes("scripts/config/paint_pc.cfg", a.stock_);
                                auto paintTree = cfgValue(Json::parse(Config(paintCfg).json()));
                                require(paintTree.at("Paints").contains("spn"),
                                        "Custom car paint table was not cloned");
                                auto &spnPacks = paintTree.at("Paints").at("spn");
                                require(spnPacks.size() == 9 &&
                                            spnPacks.at(0).value("livery", 0) == 0 &&
                                            spnPacks.at(0).value("packPrice", 0) == 1,
                                        "Nine-pack extra paint did not replace the default");
                                require(
                                    check.assetBytes("scripts/config/paint_pc.luac", a.stock_) !=
                                        importer::stockAsset(a.stock_,
                                                             "scripts/config/paint_PC.luac"),
                                    "Custom car paint Lua table was not cloned");
                                auto names = displayNamesFrom([&](const std::string &p) {
                                    return check.assetBytes(p, a.stock_);
                                });
                                addCarNameAliases(names, origin.mappings());
                                require(localized(names, "car_spn") == "Imported model test",
                                        "Authored ID has no generated name token");
                                ModAppearance importedAppearance(check, a.stock_, names);
                                bool decorated = false;
                                for (const auto &paint : importedAppearance.paints)
                                    if (paint.car == "spn" && !paint.resource.empty()) {
                                        require(bool(importedAppearance.decal(paint)),
                                                "Missing cloned decal " + paint.resource);
                                        decorated = true;
                                    }
                                require(decorated, "Custom car has no copied donor decals");
                                g_timeout_add(
                                    500,
                                    +[](gpointer p) -> gboolean {
                                        auto &a = *static_cast<ModelImportDialog *>(p);
                                        try {
                                            auto *window = gtk_widget_get_window(a.dialog_);
                                            auto *image = gdk_pixbuf_get_from_window(
                                                window, 0, 0, gdk_window_get_width(window),
                                                gdk_window_get_height(window));
                                            require(image, "Could not capture importer dialog");
                                            GError *error = nullptr;
                                            auto path = a.smokePath_.u8string() + ".png";
                                            bool saved = gdk_pixbuf_save(image, path.c_str(), "png",
                                                                         &error, nullptr);
                                            g_object_unref(image);
                                            if (error) {
                                                std::string message = error->message;
                                                g_error_free(error);
                                                throw std::runtime_error(message);
                                            }
                                            require(saved, "Screenshot failed");
                                        } catch (const std::exception &e) {
                                            a.smokeError_ = e.what();
                                        }
                                        gtk_dialog_response(GTK_DIALOG(a.dialog_),
                                                            GTK_RESPONSE_ACCEPT);
                                        return G_SOURCE_REMOVE;
                                    },
                                    p);
                                return G_SOURCE_REMOVE;
                            }
                        } catch (const std::exception &e) {
                            a.smokeError_ = e.what();
                            gtk_dialog_response(GTK_DIALOG(a.dialog_), GTK_RESPONSE_CANCEL);
                        }
                        return G_SOURCE_REMOVE;
                    },
                    this);
            while (gtk_dialog_run(GTK_DIALOG(dialog_)) == GTK_RESPONSE_ACCEPT) {
                try {
                    if (!preview_)
                        preview();
                    require(bool(preview_), "Preview the conversion first");
                    std::string name = gtk_entry_get_text(GTK_ENTRY(name_));
                    require(!name.empty(), "Enter an in-game car name");
                    fs::path destination;
                    if (!smokePath_.empty())
                        destination = fs::u8path(smokePath_.u8string() + "-run");
                    else
                        destination = fs::temp_directory_path() /
                                      fs::u8path("reriff-customs-import-" + newPackageId());
                    require(!fs::exists(destination),
                            "Import workspace already exists; close the editor and try again");
                    auto plan = effectivePlan();
                    importer::exportModel(stock_, source_, selected(), options(), destination, name,
                                          overwrite(), packageId_, &plan, authoredId());
                    result = destination;
                    break;
                } catch (const std::exception &e) {
                    error(e);
                }
            }
        } catch (...) {
            gtk_widget_destroy(dialog_);
            throw;
        }
        gtk_widget_destroy(dialog_);
        require(smokeError_.empty(), smokeError_);
        return result;
    }
};
} // namespace livery
