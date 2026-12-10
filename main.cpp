#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <sstream>

using namespace geode::prelude;

// Geometrize JSON: type 4 = rotated ellipse, data = [x, y, rx, ry, angleDeg]
static void importShapes(LevelEditorLayer* editor, asp::fs::Path const& path) {
    auto text = file::readString(path);
    if (text.isErr()) {
        FLAlertLayer::create("Error", "Can't read the file", "OK")->show();
        return;
    }
    auto parsed = matjson::parse(text.unwrap());
    if (parsed.isErr()) {
        FLAlertLayer::create("Error", "Invalid JSON", "OK")->show();
        return;
    }
    auto json = parsed.unwrap();
    if (!json.isArray()) {
        FLAlertLayer::create("Error", "JSON must be a list of shapes", "OK")->show();
        return;
    }

    int circleId = (int)Mod::get()->getSettingValue<int64_t>("circle-id");
    float k = (float)Mod::get()->getSettingValue<double>("scale-factor");
    const float baseSize = 30.f; // circle object diameter at scale 1 (verify)

    auto shapes = json.asArray().unwrap();

    // canvas height for y flip (type 0 = background rect)
    float height = 0;
    for (auto& s : shapes) {
        if (s["type"].asInt().unwrapOr(-1) == 0) {
            height = (float)s["data"][3].asDouble().unwrapOr(0);
            break;
        }
    }

    std::ostringstream out;
    int count = 0;
    for (auto& s : shapes) {
        if (s["type"].asInt().unwrapOr(-1) != 4) continue;
        auto const& d = s["data"];
        float x = (float)d[0].asDouble().unwrapOr(0);
        float y = (float)d[1].asDouble().unwrapOr(0);
        float rx = (float)d[2].asDouble().unwrapOr(1);
        float ry = (float)d[3].asDouble().unwrapOr(1);
        float a = (float)d[4].asDouble().unwrapOr(0);

        out << "1," << circleId
            << ",2," << x * k
            << ",3," << (height - y) * k
            << ",6," << -a
            << ",128," << (2 * rx * k / baseSize)
            << ",129," << (2 * ry * k / baseSize)
            << ";";
        count++;
    }
    editor->createObjectsFromString(out.str(), true, true);
    FLAlertLayer::create("Done", fmt::format("Placed {} shapes", count), "OK")->show();
}

class $modify(GeoPauseLayer, EditorPauseLayer) {
    struct Fields {
        async::TaskHolder<file::PickResult> m_holder;
    };

    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Import JSON"), this, menu_selector(GeoPauseLayer::onImport)
        );
        menu->addChild(btn);
        menu->setPosition({70.f, 30.f});
        this->addChild(menu);
        return true;
    }

    void onImport(CCObject*) {
        m_fields->m_holder.spawn(
            file::pick(file::PickMode::OpenFile, file::FilePickOptions {
                .filters = { file::FilePickOptions::Filter {
                    .description = "JSON",
                    .files = { "*.json" },
                }}
            }),
            [this](file::PickResult result) {
                if (result.isErr()) {
                    FLAlertLayer::create("Error", "Unable to select file", "OK")->show();
                    return;
                }
                auto picked = std::move(result).unwrap();
                if (!picked.has_value()) return;
                importShapes(m_editorLayer, *picked);
            }
        );
    }
};
