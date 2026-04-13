#ifndef IDC_OCILIB_WRAPPER_H
#define IDC_OCILIB_WRAPPER_H

#include <cstdarg>
#include <memory>
#include <string>
#include <vector>

#include "ocilib.hpp"

namespace idc
{

struct cda_def
{
    int rc=0;
    unsigned long rpc=0;
    char message[2048]={0};
};

class connection;

class sqlstatement
{
public:
    sqlstatement();
    explicit sqlstatement(connection *conn);
    ~sqlstatement();

    int connect(connection *conn);
    bool isopen() const;
    int disconnect();

    int prepare(const std::string &strsql) { return prepare(strsql.c_str()); }
    int prepare(const char *fmt,...);

    int bindin(unsigned int position,int &value);
    int bindin(unsigned int position,long &value);
    int bindin(unsigned int position,unsigned int &value);
    int bindin(unsigned int position,unsigned long &value);
    int bindin(unsigned int position,float &value);
    int bindin(unsigned int position,double &value);
    int bindin(unsigned int position,char *value,unsigned int len=2000);
    int bindin(unsigned int position,std::string &value,unsigned int len=2000);

    int bindout(unsigned int position,int &value);
    int bindout(unsigned int position,long &value);
    int bindout(unsigned int position,unsigned int &value);
    int bindout(unsigned int position,unsigned long &value);
    int bindout(unsigned int position,float &value);
    int bindout(unsigned int position,double &value);
    int bindout(unsigned int position,char *value,unsigned int len=2000);
    int bindout(unsigned int position,std::string &value,unsigned int len=2000);

    int execute();
    int execute(const char *fmt,...);
    int next();

    int rc() const { return m_cda.rc; }
    unsigned long rpc() const { return m_cda.rpc; }
    const char *message() const { return m_cda.message; }
    const char *sql() const { return m_sql.c_str(); }

private:
    enum class bind_type
    {
        type_int,
        type_long,
        type_uint,
        type_ulong,
        type_float,
        type_double,
        type_char,
        type_string
    };

    struct bind_info
    {
        unsigned int position=0;
        bind_type type=bind_type::type_string;
        void *value=nullptr;
        unsigned int len=0;
    };

    connection *m_conn=nullptr;
    std::unique_ptr<ocilib::Statement> m_stmt;
    std::unique_ptr<ocilib::Resultset> m_resultset;
    std::vector<bind_info> m_in_binds;
    std::vector<bind_info> m_out_binds;
    std::vector<big_int> m_bigint_binds;
    std::vector<big_uint> m_biguint_binds;
    std::vector<ocilib::ostring> m_text_binds;
    std::string m_sql;
    cda_def m_cda;
    bool m_prepared=false;
    bool m_query=false;

    int bind_input(const bind_info &bind);
    void fill_output(const bind_info &bind,const ocilib::Resultset &rs);
    int execute_prepared();
    int execute_direct(const std::string &sql);
    void set_error(const ocilib::Exception &ex);
    void clear_error();
};

class connection
{
public:
    connection();
    ~connection();

    int connecttodb(const std::string &connstr,const std::string &charset,bool autocommitopt=false);
    bool isopen() const;
    int commit();
    int rollback();
    int disconnect();
    int execute(const char *fmt,...);

    int rc() const { return m_cda.rc; }
    unsigned long rpc() const { return m_cda.rpc; }
    const char *message() const { return m_cda.message; }

private:
    friend class sqlstatement;

    std::unique_ptr<ocilib::Connection> m_conn;
    cda_def m_cda;
    bool m_autocommit=false;

    void clear_error();
    void set_error(const ocilib::Exception &ex);
};

}

#endif
