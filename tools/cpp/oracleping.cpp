#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "ocilib.hpp"

#include "project_config.h"

using namespace idc;

namespace
{

struct parsed_connstr
{
    std::string user;
    std::string password;
    std::string db;
};

parsed_connstr parse_connstr(const std::string &connstr)
{
    const auto slash=connstr.find('/');
    const auto at=connstr.find('@',slash == std::string::npos ? 0 : slash + 1);

    if (slash == std::string::npos || at == std::string::npos || slash == 0 || at <= slash + 1 || at + 1 >= connstr.size())
    {
        throw std::runtime_error("invalid connection string, expected username/password@db");
    }

    return parsed_connstr{
        connstr.substr(0, slash),
        connstr.substr(slash + 1, at - slash - 1),
        connstr.substr(at + 1)
    };
}

}

int main(int argc,char *argv[])
{
    try
    {
        const std::string config_path=(argc > 1) ? argv[1] : detect_project_config_path();
        project_config config;

        if (!config.load(config_path))
        {
            std::cerr << "load config failed: " << config_path << '\n';
            return 1;
        }

        const auto connstr=config.get("oracle","connstr");
        const auto wallet_path=resolve_project_path(config.get("oracle","wallet_path"),config);

        if (connstr.empty())
        {
            std::cerr << "oracle.connstr is empty\n";
            return 1;
        }

        if (!wallet_path.empty()) setenv("TNS_ADMIN",wallet_path.c_str(),1);

        const auto parsed=parse_connstr(connstr);

        ocilib::Environment::Initialize();
        ocilib::Connection conn(parsed.db,parsed.user,parsed.password);
        ocilib::Statement stmt(conn);
        stmt.Execute("select to_char(sysdate, 'YYYY-MM-DD HH24:MI:SS') from dual");

        auto rs=stmt.GetResultset();
        if (!rs.Next())
        {
            std::cerr << "query returned no rows\n";
            conn.Close();
            ocilib::Environment::Cleanup();
            return 1;
        }

        std::cout << "connected: " << rs.Get<std::string>(1) << '\n';

        conn.Close();
        ocilib::Environment::Cleanup();
        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr << ex.what() << '\n';
        try
        {
            ocilib::Environment::Cleanup();
        }
        catch (...)
        {
        }
        return 1;
    }
}
