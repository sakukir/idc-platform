#include "project_config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

namespace idc
{

namespace
{

std::string trim(const std::string &value)
{
    const auto first=value.find_first_not_of(" \t\r\n");
    if (first==std::string::npos) return "";

    const auto last=value.find_last_not_of(" \t\r\n");
    return value.substr(first,last-first+1);
}

std::string strip_comment(const std::string &value)
{
    bool in_quote=false;

    for (size_t i=0;i<value.size();++i)
    {
        if (value[i]=='"') in_quote=!in_quote;
        if (!in_quote && (value[i]=='#' || value[i]==';')) return value.substr(0,i);
    }

    return value;
}

std::vector<std::string> candidate_paths()
{
    std::vector<std::string> paths;

    if (const char *env=std::getenv("PROJECT_CONFIG_FILE"); env && *env) paths.emplace_back(env);
    if (const char *env=std::getenv("PROJECT_ROOT"); env && *env) paths.emplace_back(std::string(env)+"/conf/config.ini");

    paths.emplace_back("/project/conf/config.ini");
    paths.emplace_back("/home/ubuntu/project/conf/config.ini");
    paths.emplace_back("conf/config.ini");

    return paths;
}

bool file_exists(const std::string &path)
{
    std::ifstream ifs(path);
    return ifs.good();
}

}

bool project_config::load(const std::string &path)
{
    m_sections.clear();
    m_path=path;
    m_error.clear();
    m_loaded=false;

    std::ifstream file(path);
    if (!file.is_open())
    {
        m_error="open config failed: "+path;
        return false;
    }

    std::string section;
    std::string line;

    while (std::getline(file,line))
    {
        line=trim(strip_comment(line));
        if (line.empty()) continue;

        if (line.front()=='[' && line.back()==']')
        {
            section=trim(line.substr(1,line.size()-2));
            continue;
        }

        const auto pos=line.find('=');
        if (pos==std::string::npos) continue;

        const std::string key=trim(line.substr(0,pos));
        const std::string value=trim(line.substr(pos+1));

        if (!section.empty() && !key.empty()) m_sections[section][key]=value;
    }

    m_loaded=true;
    return true;
}

std::string project_config::get(const std::string &section,const std::string &key,const std::string &default_value) const
{
    const auto it_section=m_sections.find(section);
    if (it_section==m_sections.end()) return default_value;

    const auto it_key=it_section->second.find(key);
    if (it_key==it_section->second.end()) return default_value;

    return it_key->second;
}

std::string detect_project_config_path()
{
    const auto paths=candidate_paths();

    for (const auto &path : paths)
    {
        if (file_exists(path)) return path;
    }

    return paths.empty() ? "" : paths.front();
}

project_config load_project_config()
{
    project_config config;
    config.load(detect_project_config_path());
    return config;
}

std::string resolve_project_path(const std::string &path_value,const project_config &config)
{
    if (path_value.empty()) return path_value;

    const auto project_root=config.get("paths","project_root");
    if (project_root.empty()) return path_value;

    constexpr const char *legacy_root="/project";
    if (path_value.rfind(legacy_root,0)!=0 || project_root==legacy_root) return path_value;

    return project_root + path_value.substr(std::char_traits<char>::length(legacy_root));
}

}
