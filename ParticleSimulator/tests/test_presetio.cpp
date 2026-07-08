#include <cstdio>

#include "core/PresetIO.hpp"
#include "test_framework.hpp"

using namespace ps;

namespace {
SimConfig make_cfg() {
    SimConfig cfg;
    cfg.typeCount = 4;
    cfg.particleCount = 5000;   // environment field: must NOT be carried by preset
    cfg.threads = 7;            // environment field
    cfg.dt = 0.02f;
    cfg.friction = 0.2f;
    cfg.forceScale = 33.0f;
    cfg.beta = 0.35f;
    cfg.maxSpeed = 250.0f;
    cfg.boundary = BoundaryMode::Bounce;
    return cfg;
}
} // namespace

TEST(preset_roundtrip_behaviour_fields) {
    SimConfig cfg = make_cfg();
    RuleMatrix rules(4);
    rules.randomize(11, 20.0f, 70.0f);
    std::vector<ParticleType> types(4);
    for (int i = 0; i < 4; ++i) types[i] = default_type(i);
    types[1].name = "Custom";
    types[1].r = 0.12f; types[1].g = 0.34f; types[1].b = 0.56f;
    types[1].size = 3.5f;

    ReactionSet reactions;
    reactions.items.push_back({{0, 1}, {2}, 30.0f, 0.4f, 1.5f, true});   // A+B->C
    reactions.items.push_back({{3}, {0, 1}, 0.0f, 0.05f, -0.5f, true});  // decay

    const std::string jsonText = preset_to_json("MyPreset", cfg, rules, types, reactions);

    // Environment differs on import target -> must be preserved from `base`.
    SimConfig base;
    base.particleCount = 9999;
    base.threads = 2;
    base.worldWidth = 640.0f;

    PresetData out;
    std::string err;
    CHECK_MSG(preset_from_json(jsonText, base, out, &err), err.c_str());

    // Behaviour fields come from the preset.
    CHECK(out.name == "MyPreset");
    CHECK(out.cfg.typeCount == 4);
    CHECK(out.cfg.boundary == BoundaryMode::Bounce);
    CHECK_NEAR(out.cfg.dt, 0.02, 1e-5);
    CHECK_NEAR(out.cfg.friction, 0.2, 1e-5);
    CHECK_NEAR(out.cfg.forceScale, 33.0, 1e-3);
    CHECK_NEAR(out.cfg.beta, 0.35, 1e-5);
    CHECK_NEAR(out.cfg.maxSpeed, 250.0, 1e-3);

    // Environment fields come from `base`, NOT the preset.
    CHECK(out.cfg.particleCount == 9999);
    CHECK(out.cfg.threads == 2u);
    CHECK_NEAR(out.cfg.worldWidth, 640.0, 1e-3);

    // Rules preserved.
    for (int a = 0; a < 4; ++a)
        for (int b = 0; b < 4; ++b) {
            CHECK_NEAR(out.rules.attraction(a, b), rules.attraction(a, b), 1e-4);
            CHECK_NEAR(out.rules.radius(a, b), rules.radius(a, b), 1e-3);
        }

    // Custom type preserved.
    CHECK(out.types.size() == 4u);
    CHECK(out.types[1].name == "Custom");
    CHECK_NEAR(out.types[1].r, 0.12, 1e-4);
    CHECK_NEAR(out.types[1].size, 3.5, 1e-4);

    // Reactions preserved.
    CHECK(out.reactions.items.size() == 2u);
    CHECK(out.reactions.items[0].inputs == std::vector<int>({0, 1}));
    CHECK(out.reactions.items[0].outputs == std::vector<int>({2}));
    CHECK_NEAR(out.reactions.items[0].chance, 0.4, 1e-4);
    CHECK_NEAR(out.reactions.items[0].energyBias, 1.5, 1e-4);
    CHECK(out.reactions.items[1].inputs == std::vector<int>({3}));
    CHECK(out.reactions.items[1].outputs == std::vector<int>({0, 1}));
}

TEST(preset_file_roundtrip_with_reactions) {
    SimConfig cfg;
    cfg.typeCount = 3;
    RuleMatrix rules(3);
    rules.randomize(3, 20.0f, 60.0f);
    std::vector<ParticleType> types(3);
    for (int i = 0; i < 3; ++i) types[i] = default_type(i);

    ReactionSet rs;
    rs.items.push_back({{0, 1}, {2}, 25.0f, 0.5f, 1.0f, true});   // A+B -> C
    rs.items.push_back({{2}, {}, 0.0f, 0.02f, 0.0f, true});       // annihilation

    const std::string path = "ps_test_preset_tmp.json";
    CHECK(save_preset_file(path, "FileTest", cfg, rules, types, rs));

    PresetData out;
    std::string err;
    CHECK_MSG(load_preset_file(path, cfg, out, &err), err.c_str());
    CHECK(out.reactions.items.size() == 2u);
    CHECK(out.reactions.items[0].outputs == std::vector<int>({2}));
    CHECK(out.reactions.items[1].outputs.empty());  // annihilation survives
    CHECK(out.reactions.items[1].inputs == std::vector<int>({2}));
    std::remove(path.c_str());
}

TEST(preset_import_rejects_garbage) {
    SimConfig base;
    PresetData out;
    std::string err;
    CHECK(!preset_from_json("this is not json {{{", base, out, &err));
    CHECK(!err.empty());
}

TEST(preset_import_tolerates_missing_fields) {
    // Minimal document: only a type count. Everything else should fall back.
    const std::string text = R"({"name":"Min","typeCount":3})";
    SimConfig base = make_cfg();
    PresetData out;
    CHECK(preset_from_json(text, base, out, nullptr));
    CHECK(out.cfg.typeCount == 3);
    CHECK(out.rules.num_types() == 3);
    CHECK(out.types.size() == 3u);
    // Physics falls back to base values.
    CHECK_NEAR(out.cfg.friction, base.friction, 1e-5);
}
