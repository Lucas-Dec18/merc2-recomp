#pragma once
#include <string>

namespace merc2
{
    // Configuracao local do usuario (config/local.toml). Nunca versionada.
    struct Config
    {
        std::string isoPath;      // dump legal do usuario (BYO ISO)
        std::string ps2recompDir; // clone do PS2Recomp
        std::string workDir = "local";
    };

    // Le config/local.toml. Retorna false se nao existir ou se faltar "iso".
    bool LoadConfig(const std::string &file, Config &out, std::string &error);
}
