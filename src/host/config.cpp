#include "host/config.h"
#include <fstream>

namespace
{
    std::string Trim(std::string s)
    {
        const char *ws = " \t\r\n";
        s.erase(0, s.find_first_not_of(ws));
        s.erase(s.find_last_not_of(ws) + 1);
        return s;
    }
}

namespace merc2
{
    // Parser minimo de "chave = \"valor\"" (suficiente para config/local.toml).
    bool LoadConfig(const std::string &file, Config &out, std::string &error)
    {
        std::ifstream in(file);
        if (!in)
        {
            error = "config nao encontrada: " + file + " (copie config/local.example.toml)";
            return false;
        }
        std::string line;
        while (std::getline(in, line))
        {
            line = Trim(line);
            if (line.empty() || line[0] == '#' || line[0] == '[')
                continue;
            const auto eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string key = Trim(line.substr(0, eq));
            std::string val = Trim(line.substr(eq + 1));
            if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
                val = val.substr(1, val.size() - 2);
            if (key == "iso")
                out.isoPath = val;
            else if (key == "ps2recomp")
                out.ps2recompDir = val;
            else if (key == "workdir")
                out.workDir = val;
        }
        if (out.isoPath.empty())
        {
            error = "chave 'iso' ausente em " + file;
            return false;
        }
        return true;
    }
}
