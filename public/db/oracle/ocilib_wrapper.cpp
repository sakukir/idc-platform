#include "db/oracle/ocilib_wrapper.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <type_traits>

#include "project_config.h"

namespace idc
{

namespace
{

std::once_flag g_env_once;

std::string formatv(const char *fmt,va_list ap)
{
    va_list ap_copy;
    va_copy(ap_copy,ap);
    const int size=std::vsnprintf(nullptr,0,fmt,ap_copy);
    va_end(ap_copy);

    if (size<=0) return "";

    std::string output(static_cast<size_t>(size)+1,'\0');
    std::vsnprintf(output.data(),output.size(),fmt,ap);
    output.resize(static_cast<size_t>(size));
    return output;
}

std::string trim_lower(std::string value)
{
    value.erase(value.begin(),std::find_if(value.begin(),value.end(),[](unsigned char ch){ return !std::isspace(ch); }));
    std::transform(value.begin(),value.end(),value.begin(),[](unsigned char ch){ return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool is_query_sql(const std::string &sql)
{
    const auto normalized=trim_lower(sql);
    return normalized.rfind("select",0)==0 || normalized.rfind("with",0)==0;
}

std::string bind_name(unsigned int position)
{
    return ":" + std::to_string(position);
}

struct parsed_connstr
{
    std::string user;
    std::string password;
    std::string db;
};

parsed_connstr parse_connstr(const std::string &connstr)
{
    const auto slash=connstr.find('/');
    const auto at=connstr.find('@',slash==std::string::npos ? 0 : slash+1);

    if (slash==std::string::npos || at==std::string::npos || slash==0 || at<=slash+1 || at+1>=connstr.size())
    {
        throw std::runtime_error("invalid connection string, expected username/password@db");
    }

    return parsed_connstr{
        connstr.substr(0,slash),
        connstr.substr(slash+1,at-slash-1),
        connstr.substr(at+1)
    };
}

void ensure_environment(const project_config &config)
{
    const auto wallet_path=resolve_project_path(config.get("oracle","wallet_path"),config);
    if (!wallet_path.empty()) setenv("TNS_ADMIN",wallet_path.c_str(),1);

    std::call_once(g_env_once,[]()
    {
        ocilib::Environment::Initialize(ocilib::Environment::Default);
    });
}

std::string get_result_text(const ocilib::Resultset &rs,unsigned int position)
{
    return rs.Get<ocilib::ostring>(position);
}

template <typename T>
void assign_number(T &target,const std::string &value)
{
    if (value.empty())
    {
        target=0;
        return;
    }

    if constexpr (std::is_same_v<T,int>) target=std::stoi(value);
    else if constexpr (std::is_same_v<T,long>) target=std::stol(value);
    else if constexpr (std::is_same_v<T,unsigned int>) target=static_cast<unsigned int>(std::stoul(value));
    else if constexpr (std::is_same_v<T,unsigned long>) target=std::stoul(value);
    else if constexpr (std::is_same_v<T,float>) target=std::stof(value);
    else if constexpr (std::is_same_v<T,double>) target=std::stod(value);
}

}

connection::connection()=default;

connection::~connection()
{
    disconnect();
}

void connection::clear_error()
{
    m_cda={};
}

void connection::set_error(const ocilib::Exception &ex)
{
    m_cda.rc=ex.GetOracleErrorCode();
    std::snprintf(m_cda.message,sizeof(m_cda.message),"%s",ex.what() ? ex.what() : "");
}

int connection::connecttodb(const std::string &connstr,const std::string &,bool autocommitopt)
{
    clear_error();

    try
    {
        const auto config=load_project_config();
        ensure_environment(config);

        const auto effective_connstr=!connstr.empty() ? connstr : config.get("oracle","connstr");
        const auto parsed=parse_connstr(effective_connstr);

        m_conn=std::make_unique<ocilib::Connection>(parsed.db,parsed.user,parsed.password);
        m_autocommit=autocommitopt;
        m_conn->SetAutoCommit(autocommitopt);
        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
    catch (const std::exception &ex)
    {
        m_cda.rc=-1;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s",ex.what());
        return m_cda.rc;
    }
}

bool connection::isopen() const
{
    return static_cast<bool>(m_conn);
}

int connection::commit()
{
    clear_error();

    try
    {
        if (m_conn) m_conn->Commit();
        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

int connection::rollback()
{
    clear_error();

    try
    {
        if (m_conn) m_conn->Rollback();
        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

int connection::disconnect()
{
    clear_error();
    m_conn.reset();
    return 0;
}

int connection::execute(const char *fmt,...)
{
    clear_error();

    if (!m_conn)
    {
        m_cda.rc=-1;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s","database is not connected");
        return m_cda.rc;
    }

    va_list ap;
    va_start(ap,fmt);
    const std::string sql=formatv(fmt,ap);
    va_end(ap);

    try
    {
        ocilib::Statement stmt(*m_conn);
        stmt.Execute(sql);
        m_cda.rpc=stmt.GetAffectedRows();
        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

sqlstatement::sqlstatement()=default;

sqlstatement::sqlstatement(connection *conn)
{
    connect(conn);
}

sqlstatement::~sqlstatement()
{
    disconnect();
}

void sqlstatement::clear_error()
{
    m_cda={};
}

void sqlstatement::set_error(const ocilib::Exception &ex)
{
    m_cda.rc=ex.GetOracleErrorCode();
    std::snprintf(m_cda.message,sizeof(m_cda.message),"%s",ex.what() ? ex.what() : "");
}

int sqlstatement::connect(connection *conn)
{
    m_conn=conn;
    m_stmt.reset();
    m_resultset.reset();
    m_prepared=false;
    return 0;
}

bool sqlstatement::isopen() const
{
    return m_conn!=nullptr && m_conn->isopen();
}

int sqlstatement::disconnect()
{
    m_stmt.reset();
    m_resultset.reset();
    m_conn=nullptr;
    m_prepared=false;
    return 0;
}

int sqlstatement::prepare(const char *fmt,...)
{
    clear_error();

    if (!m_conn || !m_conn->m_conn)
    {
        m_cda.rc=-1;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s","database is not connected");
        return m_cda.rc;
    }

    va_list ap;
    va_start(ap,fmt);
    m_sql=formatv(fmt,ap);
    va_end(ap);

    try
    {
        m_stmt.reset();
        m_resultset.reset();
        m_query=is_query_sql(m_sql);
        m_prepared=true;

        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

int sqlstatement::bind_input(const bind_info &bind)
{
    if (!m_stmt) return 0;

    const auto name=bind_name(bind.position);

    switch (bind.type)
    {
        case bind_type::type_int:    m_stmt->Bind(name,*static_cast<int *>(bind.value),ocilib::BindInfo::In); break;
        case bind_type::type_long:
        {
            m_bigint_binds.push_back(*static_cast<long *>(bind.value));
            m_stmt->Bind(name,m_bigint_binds.back(),ocilib::BindInfo::In);
            break;
        }
        case bind_type::type_uint:   m_stmt->Bind(name,*static_cast<unsigned int *>(bind.value),ocilib::BindInfo::In); break;
        case bind_type::type_ulong:
        {
            m_biguint_binds.push_back(*static_cast<unsigned long *>(bind.value));
            m_stmt->Bind(name,m_biguint_binds.back(),ocilib::BindInfo::In);
            break;
        }
        case bind_type::type_float:  m_stmt->Bind(name,*static_cast<float *>(bind.value),ocilib::BindInfo::In); break;
        case bind_type::type_double: m_stmt->Bind(name,*static_cast<double *>(bind.value),ocilib::BindInfo::In); break;
        case bind_type::type_char:
        {
            m_text_binds.emplace_back(static_cast<char *>(bind.value));
            m_stmt->Bind(name,m_text_binds.back(),bind.len,ocilib::BindInfo::In);
            break;
        }
        case bind_type::type_string: m_stmt->Bind(name,*static_cast<std::string *>(bind.value),bind.len,ocilib::BindInfo::In); break;
    }

    return 0;
}

int sqlstatement::bindin(unsigned int position,int &value)
{
    m_in_binds.push_back({position,bind_type::type_int,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,long &value)
{
    m_in_binds.push_back({position,bind_type::type_long,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,unsigned int &value)
{
    m_in_binds.push_back({position,bind_type::type_uint,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,unsigned long &value)
{
    m_in_binds.push_back({position,bind_type::type_ulong,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,float &value)
{
    m_in_binds.push_back({position,bind_type::type_float,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,double &value)
{
    m_in_binds.push_back({position,bind_type::type_double,&value,0});
    return 0;
}

int sqlstatement::bindin(unsigned int position,char *value,unsigned int len)
{
    m_in_binds.push_back({position,bind_type::type_char,value,len});
    return 0;
}

int sqlstatement::bindin(unsigned int position,std::string &value,unsigned int len)
{
    m_in_binds.push_back({position,bind_type::type_string,&value,len});
    return 0;
}

int sqlstatement::bindout(unsigned int position,int &value)
{
    m_out_binds.push_back({position,bind_type::type_int,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,long &value)
{
    m_out_binds.push_back({position,bind_type::type_long,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,unsigned int &value)
{
    m_out_binds.push_back({position,bind_type::type_uint,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,unsigned long &value)
{
    m_out_binds.push_back({position,bind_type::type_ulong,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,float &value)
{
    m_out_binds.push_back({position,bind_type::type_float,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,double &value)
{
    m_out_binds.push_back({position,bind_type::type_double,&value,0});
    return 0;
}

int sqlstatement::bindout(unsigned int position,char *value,unsigned int len)
{
    m_out_binds.push_back({position,bind_type::type_char,value,len});
    return 0;
}

int sqlstatement::bindout(unsigned int position,std::string &value,unsigned int len)
{
    m_out_binds.push_back({position,bind_type::type_string,&value,len});
    return 0;
}

int sqlstatement::execute_prepared()
{
    m_stmt=std::make_unique<ocilib::Statement>(*m_conn->m_conn);
    m_stmt->Prepare(m_sql);
    m_bigint_binds.clear();
    m_biguint_binds.clear();
    m_text_binds.clear();

    for (const auto &bind : m_in_binds) bind_input(bind);

    m_stmt->ExecutePrepared();

    if (m_query) m_resultset=std::make_unique<ocilib::Resultset>(m_stmt->GetResultset());
    else m_cda.rpc=m_stmt->GetAffectedRows();

    return 0;
}

int sqlstatement::execute_direct(const std::string &sql)
{
    if (!m_stmt) m_stmt=std::make_unique<ocilib::Statement>(*m_conn->m_conn);

    m_query=is_query_sql(sql);
    m_stmt->Execute(sql);

    if (m_query) m_resultset=std::make_unique<ocilib::Resultset>(m_stmt->GetResultset());
    else m_cda.rpc=m_stmt->GetAffectedRows();

    return 0;
}

int sqlstatement::execute()
{
    clear_error();

    if (!m_conn || !m_conn->m_conn)
    {
        m_cda.rc=-1;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s","database is not connected");
        return m_cda.rc;
    }

    try
    {
        m_cda.rpc=0;
        m_resultset.reset();

        if (m_prepared) return execute_prepared();
        if (!m_sql.empty()) return execute_direct(m_sql);

        m_cda.rc=-1;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s","sql is empty");
        return m_cda.rc;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

int sqlstatement::execute(const char *fmt,...)
{
    va_list ap;
    va_start(ap,fmt);
    m_sql=formatv(fmt,ap);
    va_end(ap);
    m_prepared=false;
    return execute();
}

void sqlstatement::fill_output(const bind_info &bind,const ocilib::Resultset &rs)
{
    const auto value=get_result_text(rs,bind.position);

    switch (bind.type)
    {
        case bind_type::type_int: assign_number(*static_cast<int *>(bind.value),value); break;
        case bind_type::type_long: assign_number(*static_cast<long *>(bind.value),value); break;
        case bind_type::type_uint: assign_number(*static_cast<unsigned int *>(bind.value),value); break;
        case bind_type::type_ulong: assign_number(*static_cast<unsigned long *>(bind.value),value); break;
        case bind_type::type_float: assign_number(*static_cast<float *>(bind.value),value); break;
        case bind_type::type_double: assign_number(*static_cast<double *>(bind.value),value); break;
        case bind_type::type_char:
        {
            auto *out=static_cast<char *>(bind.value);
            if (bind.len==0) break;
            std::snprintf(out,bind.len+1,"%s",value.c_str());
            break;
        }
        case bind_type::type_string:
            *static_cast<std::string *>(bind.value)=value;
            break;
    }
}

int sqlstatement::next()
{
    clear_error();

    if (!m_resultset)
    {
        m_cda.rc=1403;
        std::snprintf(m_cda.message,sizeof(m_cda.message),"%s","resultset is empty");
        return m_cda.rc;
    }

    try
    {
        if (!m_resultset->Next())
        {
            m_cda.rc=1403;
            return m_cda.rc;
        }

        for (const auto &bind : m_out_binds) fill_output(bind,*m_resultset);

        ++m_cda.rpc;
        return 0;
    }
    catch (const ocilib::Exception &ex)
    {
        set_error(ex);
        return m_cda.rc == 0 ? -1 : m_cda.rc;
    }
}

}
