#include "core/Config.hpp"

#include <fstream>
#include <sstream>

namespace ps {

bool parse_boundary(const std::string& name, BoundaryMode& out) {
    if (name == "wrap")   { out = BoundaryMode::Wrap;   return true; }
    if (name == "bounce") { out = BoundaryMode::Bounce; return true; }
    if (name == "clamp")  { out = BoundaryMode::Clamp;  return true; }
    if (name == "absorb") { out = BoundaryMode::Absorb; return true; }
    return false;
}

std::string serialize_config(const SimConfig& cfg, const RuleMatrix& rules) {
    std::ostringstream os;
    os << "# ParticleSimulator configuration\n";
    os << "worldWidth " << cfg.worldWidth << "\n";
    os << "worldHeight " << cfg.worldHeight << "\n";
    os << "typeCount " << cfg.typeCount << "\n";
    os << "particleCount " << cfg.particleCount << "\n";
    os << "boundary " << to_string(cfg.boundary) << "\n";
    os << "dt " << cfg.dt << "\n";
    os << "timeScale " << cfg.timeScale << "\n";
    os << "friction " << cfg.friction << "\n";
    os << "forceScale " << cfg.forceScale << "\n";
    os << "beta " << cfg.beta << "\n";
    os << "maxSpeed " << cfg.maxSpeed << "\n";
    os << "approximate " << (cfg.approximate ? 1 : 0) << "\n";
    os << "theta " << cfg.theta << "\n";
    os << "threads " << cfg.threads << "\n";
    os << "seed " << cfg.seed << "\n";
    os << "minRuleRadius " << cfg.minRuleRadius << "\n";
    os << "maxRuleRadius " << cfg.maxRuleRadius << "\n";

    // Rule table: one line per ordered type pair.
    const int n = rules.num_types();
    os << "rules " << n << "\n";
    for (int a = 0; a < n; ++a) {
        for (int b = 0; b < n; ++b) {
            os << "rule " << a << " " << b << " "
               << rules.attraction(a, b) << " " << rules.radius(a, b) << "\n";
        }
    }
    return os.str();
}

bool parse_config(const std::string& text, SimConfig& outCfg, RuleMatrix& outRules) {
    std::istringstream is(text);
    std::string line;
    bool rulesSized = false;

    while (std::getline(is, line)) {
        // Strip trailing carriage return (Windows line endings).
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ls(line);
        std::string key;
        if (!(ls >> key)) continue;      // blank line
        if (key.empty() || key[0] == '#') continue;  // comment

        if (key == "worldWidth")       ls >> outCfg.worldWidth;
        else if (key == "worldHeight") ls >> outCfg.worldHeight;
        else if (key == "typeCount")   ls >> outCfg.typeCount;
        else if (key == "particleCount") ls >> outCfg.particleCount;
        else if (key == "boundary") {
            std::string b; ls >> b; parse_boundary(b, outCfg.boundary);
        }
        else if (key == "dt")          ls >> outCfg.dt;
        else if (key == "timeScale")   ls >> outCfg.timeScale;
        else if (key == "friction")    ls >> outCfg.friction;
        else if (key == "forceScale")  ls >> outCfg.forceScale;
        else if (key == "beta")        ls >> outCfg.beta;
        else if (key == "maxSpeed")    ls >> outCfg.maxSpeed;
        else if (key == "approximate") { int a = 0; ls >> a; outCfg.approximate = (a != 0); }
        else if (key == "theta")       ls >> outCfg.theta;
        else if (key == "threads")     ls >> outCfg.threads;
        else if (key == "seed")        ls >> outCfg.seed;
        else if (key == "minRuleRadius") ls >> outCfg.minRuleRadius;
        else if (key == "maxRuleRadius") ls >> outCfg.maxRuleRadius;
        else if (key == "rules") {
            int n = 0; ls >> n;
            outRules.resize(n);
            rulesSized = true;
        }
        else if (key == "rule") {
            int a = 0, b = 0; float attraction = 0.0f, radius = 0.0f;
            ls >> a >> b >> attraction >> radius;
            if (!rulesSized) return false;  // "rule" before "rules N"
            if (a >= 0 && a < outRules.num_types() &&
                b >= 0 && b < outRules.num_types()) {
                outRules.set(a, b, attraction, radius);
            }
        }
        // Unknown keys are silently ignored for forward compatibility.
    }
    return true;
}

bool save_config_file(const std::string& path, const SimConfig& cfg, const RuleMatrix& rules) {
    std::ofstream os(path, std::ios::binary);
    if (!os) return false;
    os << serialize_config(cfg, rules);
    return static_cast<bool>(os);
}

bool load_config_file(const std::string& path, SimConfig& outCfg, RuleMatrix& outRules) {
    std::ifstream is(path, std::ios::binary);
    if (!is) return false;
    std::ostringstream ss;
    ss << is.rdbuf();
    return parse_config(ss.str(), outCfg, outRules);
}

} // namespace ps
