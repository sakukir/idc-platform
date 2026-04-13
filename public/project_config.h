#ifndef IDC_PROJECT_CONFIG_H
#define IDC_PROJECT_CONFIG_H

#include <string>
#include <unordered_map>

namespace idc
{

class project_config
{
public:
    using section_map = std::unordered_map<std::string, std::string>;

    bool load(const std::string &path);
    bool loaded() const { return m_loaded; }

    const std::string &path() const { return m_path; }
    const std::string &error() const { return m_error; }

    std::string get(const std::string &section,const std::string &key,const std::string &default_value="") const;

private:
    std::unordered_map<std::string, section_map> m_sections;
    std::string m_path;
    std::string m_error;
    bool m_loaded=false;
};

std::string detect_project_config_path();
project_config load_project_config();
std::string resolve_project_path(const std::string &path_value,const project_config &config);

}

#endif
