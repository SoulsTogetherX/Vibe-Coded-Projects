#include "core/PresetIO.hpp"

#include <algorithm>
#include <exception>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace ps {

using nlohmann::json;

std::string preset_to_json(const std::string& name, const SimConfig& cfg,
                           const RuleMatrix& rules,
                           const std::vector<ParticleType>& types,
                           const ReactionSet& reactions) {
    json j;
    j["format"] = "particlesim-preset";
    j["version"] = 1;
    j["name"] = name;
    j["typeCount"] = cfg.typeCount;

    j["physics"] = {
        {"dt", cfg.dt},
        {"timeScale", cfg.timeScale},
        {"friction", cfg.friction},
        {"forceScale", cfg.forceScale},
        {"beta", cfg.beta},
        {"maxSpeed", cfg.maxSpeed},
        {"boundary", to_string(cfg.boundary)},
        {"minRuleRadius", cfg.minRuleRadius},
        {"maxRuleRadius", cfg.maxRuleRadius},
        {"approximate", cfg.approximate},
        {"theta", cfg.theta},
    };

    json jtypes = json::array();
    for (const auto& t : types) {
        jtypes.push_back({{"name", t.name},
                          {"color", {t.r, t.g, t.b}},
                          {"size", t.size},
                          {"alpha", t.alpha}});
    }
    j["types"] = std::move(jtypes);

    // Rule matrix as an n x n grid of {attraction, radius} for readability.
    const int n = rules.num_types();
    json jrules = json::array();
    for (int a = 0; a < n; ++a) {
        json row = json::array();
        for (int b = 0; b < n; ++b) {
            row.push_back({{"attraction", rules.attraction(a, b)},
                           {"radius", rules.radius(a, b)}});
        }
        jrules.push_back(std::move(row));
    }
    j["rules"] = std::move(jrules);

    // Alchemy recipes.
    json jreact = json::array();
    for (const auto& r : reactions.items) {
        jreact.push_back({{"inputs", r.inputs},
                          {"outputs", r.outputs},
                          {"radius", r.radius},
                          {"chance", r.chance},
                          {"energyBias", r.energyBias},
                          {"enabled", r.enabled}});
    }
    j["reactions"] = std::move(jreact);

    return j.dump(2);  // pretty-printed, 2-space indent
}

bool preset_from_json(const std::string& text, const SimConfig& base,
                      PresetData& out, std::string* err) {
    try {
        json j = json::parse(text);

        out.cfg = base;  // keep environment fields; override behaviour below
        out.name = j.value("name", std::string("Imported"));

        int typeCount = j.value("typeCount", base.typeCount);
        if (typeCount < 1) typeCount = 1;
        out.cfg.typeCount = typeCount;

        if (j.contains("physics")) {
            const json& p = j["physics"];
            out.cfg.dt = p.value("dt", out.cfg.dt);
            out.cfg.timeScale = p.value("timeScale", out.cfg.timeScale);
            out.cfg.friction = p.value("friction", out.cfg.friction);
            out.cfg.forceScale = p.value("forceScale", out.cfg.forceScale);
            out.cfg.beta = p.value("beta", out.cfg.beta);
            out.cfg.maxSpeed = p.value("maxSpeed", out.cfg.maxSpeed);
            out.cfg.minRuleRadius = p.value("minRuleRadius", out.cfg.minRuleRadius);
            out.cfg.maxRuleRadius = p.value("maxRuleRadius", out.cfg.maxRuleRadius);
            out.cfg.approximate = p.value("approximate", out.cfg.approximate);
            out.cfg.theta = p.value("theta", out.cfg.theta);
            if (p.contains("boundary"))
                parse_boundary(p["boundary"].get<std::string>(), out.cfg.boundary);
        }

        // Types: default-fill, then overlay any provided entries.
        out.types.resize(typeCount);
        for (int i = 0; i < typeCount; ++i) out.types[i] = default_type(i);
        if (j.contains("types") && j["types"].is_array()) {
            const json& jt = j["types"];
            const int count = std::min<int>(typeCount, static_cast<int>(jt.size()));
            for (int i = 0; i < count; ++i) {
                const json& t = jt[i];
                out.types[i].name = t.value("name", out.types[i].name);
                out.types[i].size = t.value("size", out.types[i].size);
                out.types[i].alpha = t.value("alpha", out.types[i].alpha);
                if (t.contains("color") && t["color"].is_array() && t["color"].size() == 3) {
                    out.types[i].r = t["color"][0].get<float>();
                    out.types[i].g = t["color"][1].get<float>();
                    out.types[i].b = t["color"][2].get<float>();
                }
            }
        }

        // Rules: start neutral, overlay provided entries.
        out.rules.resize(typeCount);
        if (j.contains("rules") && j["rules"].is_array()) {
            const json& jr = j["rules"];
            const int rows = std::min<int>(typeCount, static_cast<int>(jr.size()));
            for (int a = 0; a < rows; ++a) {
                if (!jr[a].is_array()) continue;
                const int cols = std::min<int>(typeCount, static_cast<int>(jr[a].size()));
                for (int b = 0; b < cols; ++b) {
                    const json& c = jr[a][b];
                    out.rules.set(a, b, c.value("attraction", 0.0f),
                                  c.value("radius", 0.0f));
                }
            }
        }

        // Reactions (optional).
        out.reactions.items.clear();
        if (j.contains("reactions") && j["reactions"].is_array()) {
            for (const auto& jr : j["reactions"]) {
                Reaction r;
                r.inputs = jr.value("inputs", std::vector<int>{});
                r.outputs = jr.value("outputs", std::vector<int>{});
                r.radius = jr.value("radius", 25.0f);
                r.chance = jr.value("chance", 0.5f);
                r.energyBias = jr.value("energyBias", 0.0f);
                r.enabled = jr.value("enabled", true);
                out.reactions.items.push_back(std::move(r));
            }
        }
        return true;
    } catch (const std::exception& e) {
        if (err) *err = e.what();
        return false;
    }
}

bool save_preset_file(const std::string& path, const std::string& name,
                      const SimConfig& cfg, const RuleMatrix& rules,
                      const std::vector<ParticleType>& types,
                      const ReactionSet& reactions) {
    std::ofstream os(path, std::ios::binary);
    if (!os) return false;
    os << preset_to_json(name, cfg, rules, types, reactions);
    return static_cast<bool>(os);
}

bool load_preset_file(const std::string& path, const SimConfig& base,
                      PresetData& out, std::string* err) {
    std::ifstream is(path, std::ios::binary);
    if (!is) {
        if (err) *err = "cannot open file";
        return false;
    }
    std::ostringstream ss;
    ss << is.rdbuf();
    return preset_from_json(ss.str(), base, out, err);
}

} // namespace ps
