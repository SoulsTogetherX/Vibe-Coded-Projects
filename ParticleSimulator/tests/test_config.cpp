#include "core/Config.hpp"
#include "test_framework.hpp"

using namespace ps;

TEST(config_roundtrip_preserves_scalars) {
    SimConfig cfg;
    cfg.worldWidth = 640.0f;
    cfg.worldHeight = 480.0f;
    cfg.typeCount = 4;
    cfg.particleCount = 1234;
    cfg.boundary = BoundaryMode::Bounce;
    cfg.dt = 0.02f;
    cfg.timeScale = 2.0f;
    cfg.friction = 0.25f;
    cfg.forceScale = 55.0f;
    cfg.beta = 0.4f;
    cfg.maxSpeed = 321.0f;
    cfg.threads = 3;
    cfg.seed = 42;
    cfg.minRuleRadius = 15.0f;
    cfg.maxRuleRadius = 77.0f;

    RuleMatrix rules(4);
    rules.randomize(7, cfg.minRuleRadius, cfg.maxRuleRadius);

    const std::string text = serialize_config(cfg, rules);

    SimConfig out;
    RuleMatrix outRules;
    CHECK(parse_config(text, out, outRules));

    CHECK_NEAR(out.worldWidth, 640.0, 1e-3);
    CHECK_NEAR(out.worldHeight, 480.0, 1e-3);
    CHECK(out.typeCount == 4);
    CHECK(out.particleCount == 1234);
    CHECK(out.boundary == BoundaryMode::Bounce);
    CHECK_NEAR(out.dt, 0.02, 1e-5);
    CHECK_NEAR(out.timeScale, 2.0, 1e-5);
    CHECK_NEAR(out.friction, 0.25, 1e-5);
    CHECK_NEAR(out.forceScale, 55.0, 1e-3);
    CHECK_NEAR(out.beta, 0.4, 1e-5);
    CHECK_NEAR(out.maxSpeed, 321.0, 1e-3);
    CHECK(out.threads == 3u);
    CHECK(out.seed == 42u);
}

TEST(config_roundtrip_preserves_rules) {
    SimConfig cfg;
    cfg.typeCount = 5;
    RuleMatrix rules(5);
    rules.randomize(99, 20.0f, 60.0f);

    SimConfig out;
    RuleMatrix outRules;
    CHECK(parse_config(serialize_config(cfg, rules), out, outRules));

    CHECK(outRules.num_types() == 5);
    for (int a = 0; a < 5; ++a) {
        for (int b = 0; b < 5; ++b) {
            CHECK_NEAR(outRules.attraction(a, b), rules.attraction(a, b), 1e-4);
            CHECK_NEAR(outRules.radius(a, b), rules.radius(a, b), 1e-3);
        }
    }
}

TEST(config_parse_ignores_comments_and_unknown_keys) {
    const std::string text =
        "# a comment\n"
        "\n"
        "worldWidth 200\n"
        "unknownKey 999\n"
        "particleCount 50\n";
    SimConfig out;
    RuleMatrix rules;
    CHECK(parse_config(text, out, rules));
    CHECK_NEAR(out.worldWidth, 200.0, 1e-3);
    CHECK(out.particleCount == 50);
}
