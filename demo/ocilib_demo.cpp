/*
* OCILIB - C Driver for Oracle (C Wrapper for Oracle OCI)
*
* Website: http://www.ocilib.net
*
* Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*      http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#include "ocilib.hpp"

#ifdef _MSC_VER

#if defined(OCI_CHARSET_WIDE)
#pragma comment(lib, "ocilibw.lib")
#elif defined(OCI_CHARSET_MBCS)
#pragma comment(lib, "ocilib.lib")
#endif

#endif

using namespace ocilib;

#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>

/* --------------------------------------------------------------------------------------------- *
* CONSTANTS
* --------------------------------------------------------------------------------------------- */

const OCI_Int32 ArgDatabase = 1;
const OCI_Int32 ArgUser = 2;
const OCI_Int32 ArgPassword = 3;
const OCI_Int32 ArgHome = 4;
const OCI_Int32 ArgCount = 5;
const OCI_Int32 SizeString = 260;
const OCI_Int32 SizeBuffer = 2048;
const OCI_Int32 ElemCount = 5;

const OCI_Int32 DirPathBufferSize = 64000;
const OCI_Int32 DirPathLoadSize = 100;
const OCI_Int32 DirPathLoadCount = 10;
const OCI_Int32 DirPathSizeColumn1 = 20;
const OCI_Int32 DirPathSizeColumn2 = 30;
const OCI_Int32 DirPathSizeColumn3 = 8;
const OCI_Int32 DirPathColumnCount = 3;

/* --------------------------------------------------------------------------------------------- *
* DEFINES
* --------------------------------------------------------------------------------------------- */

#ifndef OCI_SHARED_LIB
#if defined(_WINDOWS)
#if defined(OCI_CHARSET_WIDE)
#define OCI_SHARED_LIB                   "ocilibw.dll"
#else
#define OCI_SHARED_LIB                   "ocilib.dll"
#endif
#elif defined(__APPLE__)
#define OCI_SHARED_LIB                   "libocilib.dylib"
#elif defined(__hppa)
#define OCI_SHARED_LIB                   "libocilib.sl"
#else
#define OCI_SHARED_LIB                   "libocilib.so"
#endif
#endif

#define OCI_Char(s) OCI_TEXT(s)
#define oendl  std::endl

#if defined(OCI_CHARSET_WIDE)
#if defined(_MSC_VER)
#define omain           wmain
#define oarg            OCI_Char
#define oarglen         wcslen
#else
#define omain           main
#define oarg            char
#define oarglen         strlen
#endif
#else
#define omain             main
#define oarg              char
#define oarglen           strlen
#endif

#if defined(OCI_CHARSET_WIDE)
#define ocout             std::wcout
#define oostringstream    std::wostringstream
#else
#define ocout             std::cout
#define oostringstream    std::ostringstream
#endif

#define ARRAY_COUNT(t) (sizeof(t)/sizeof(t[0]))

/* --------------------------------------------------------------------------------------------- *
* LOCAL TYPES for the demo
* --------------------------------------------------------------------------------------------- */

struct Test
{
    void (*proc)(void); /* test procedure */
    bool execute;      /* do execute the procedure ? */
};

/* User translation of the test_table SQL tables rows */
struct Product
{
    OCI_Int32  code;
    String     action;
    OCI_Double price;
    Date       date;
};

/* User translation of the test_array SQL table rows */
struct TestArray
{
    OCI_Int32  val_int;
    OCI_Float  val_flt;
    OCI_Double val_dbl;
    String     val_str;
    Date       val_date;
    Clob       val_lob;
    File       val_file;
};

/* --------------------------------------------------------------------------------------------- *
* prototypes
* --------------------------------------------------------------------------------------------- */

void print_version(void);
void create_tables(void);
void drop_tables(void);
void execute_ddl(String sql);

void test_format(void);
void test_immediate(void);
void test_immediate_format(void);
void test_fetch(void);
void test_fetch_translate(void);
void test_foreach(void);
void test_foreach_translate(void);
void test_bind1(void);
void test_bind2(void);
void test_piecewise_insert(void);
void test_piecewise_fetch(void);
void test_lob(void);
void test_nested_table(void);
void test_ref_cursor(void);
void test_plsql(void);
void test_dates(void);
void test_timestamp(void);
void test_describe(void);
void test_returning(void);
void test_returning_array(void);
void test_object_insert(void);
void test_object_fetch(void);
void test_scrollable_cursor(void);
void test_collection(void);
void test_ref(void);
void test_directpath(void);
void test_bigint(void);
void test_number(void);

Product CreateProductFromQuery(const Resultset &rs);
bool    FillProductFromQuery(const Resultset &rs, Product &p);
bool    PrintProductFromQuery(const Resultset &rs);
bool    PrintProductFromObject(const Product &p);

/* ocilib test functions array */

const Test tab_test[] =
{
    { test_fetch, true },
    { test_fetch_translate, true },
    { test_foreach, true },
    { test_foreach_translate, true },
    { test_bind1, true },
    { test_bind2, true },
    { test_piecewise_insert, true },
    { test_piecewise_fetch, true },
    { test_lob, true },
    { test_nested_table, true },
    { test_ref_cursor, true },
    { test_plsql, true },
    { test_dates, true },
    { test_timestamp, true },
    { test_describe, true },
    { test_returning, true },
    { test_returning_array, true },
    { test_object_insert, true },
    { test_object_fetch, true },
    { test_scrollable_cursor, true },
    { test_collection, true },
    { test_ref, true },
    { test_directpath, true },
    {test_bigint, true},
    {test_number, true}
};

/* --------------------------------------------------------------------------------------------- *
* variables
* --------------------------------------------------------------------------------------------- */

static Connection con;

inline String GetArg(oarg *arg)
{
    return arg ? String(arg, arg + oarglen(arg)) : String();
}

/* --------------------------------------------------------------------------------------------- *
* main
* --------------------------------------------------------------------------------------------- */

Environment env(Environment::Default | Environment::Threaded);

OCI_Int32 omain(OCI_Int32 argc, oarg* argv[])
{
    String dbs;
    String usr;
    String pwd;

    /* CHECK COMMAND LINE --------------------------------------------------- */

    if (argc < (ArgCount - 1))
    {
        return EXIT_FAILURE;
    }

    /* GET ARGUMENTS ---------------------------------------------------------*/

    dbs = GetArg(argv[ArgDatabase]);
    usr = GetArg(argv[ArgUser]);
    pwd = GetArg(argv[ArgPassword]);

    try
    {
        env.EnableWarnings(true);

        ocout << OCI_Char("Connecting to ") << usr << OCI_Char("/") << pwd << OCI_Char("@") << dbs << oendl << oendl;

        con.Open(AuthInfo(env, usr, pwd), dbs);

        print_version();
        create_tables();

        /* execute tests */

        for (const auto& test : tab_test)
        {
            if (test.execute)
            {
                test.proc();
            }
        }

        drop_tables();
        con.Close();
    }
    catch (const Exception &ex)
    {
        ocout << ex.GetMessage() << oendl;
    }

    if (con)
    {
        drop_tables();
        con.Close();
    }
    return EXIT_SUCCESS;
}

/* --------------------------------------------------------------------------------------------- *
* Helpers methods
* --------------------------------------------------------------------------------------------- */

bool FillProductFromQuery(const Resultset &rs, Product &p)
{
    p.code = rs.Get<OCI_Int32>(0);
    p.action = rs.Get<String>(1);
    p.price = rs.Get<OCI_Double>(2);
    p.date = rs.Get<Date>(3);

    return true;
}

Product CreateProductFromQuery(const Resultset &rs)
{
    Product p;

    rs.Get(0, p.code);
    rs.Get(1, p.action);
    rs.Get(2, p.price);
    rs.Get(3, p.date);

    return p;
}

bool PrintProductFromQuery(const Resultset &rs)
{
    ocout << OCI_Char("> code   : ") << rs.Get<OCI_Int32>(0);
    ocout << OCI_Char(", action : ") << rs.Get<String>(1);
    ocout << OCI_Char(", price  : ") << rs.Get<OCI_Double>(2);
    ocout << OCI_Char(", date   : ") << rs.Get<Date>(3);
    ocout << oendl;
    return true;
}

bool PrintProductFromObject(const Product &p)
{
    ocout << OCI_Char("> code   : ") << p.code;
    ocout << OCI_Char(", action : ") << p.action;
    ocout << OCI_Char(", price  : ") << p.price;
    ocout << OCI_Char(", date   : ") << p.date;
    ocout << oendl;
    return true;
}

/* --------------------------------------------------------------------------------------------- *
* print_version
* --------------------------------------------------------------------------------------------- */

void print_version(void)
{
    ocout << OCI_Char("\n>>>>> OCILIB BUILD INFORMATION \n\n");

    if (env.GetImportMode() == Environment::ImportLinkage)
        ocout << OCI_Char("OCI import mode         : LINKAGE\n");
    else
        ocout << OCI_Char("OCI import mode         : RUNTIME\n");

    if (env.GetCharset() == Environment::CharsetMbcs)
        ocout << OCI_Char("Charset type            : MBCS\n");
    else
        ocout << OCI_Char("Charset type            : WIDE\n");

    ocout << OCI_Char("\n>>>>> VERSIONS INFORMATION \n\n");
    ocout << OCI_Char("OCILIB major    version : ") << OCILIB_MAJOR_VERSION << oendl;
    ocout << OCI_Char("OCILIB minor    version : ") << OCILIB_MINOR_VERSION << oendl;
    ocout << OCI_Char("OCILIB revision version : ") << OCILIB_REVISION_VERSION << oendl;
    ocout << OCI_Char("OCI compile     version : ") << env.GetCompileMajorVersion() << oendl;
    ocout << OCI_Char("OCI runtime     version : ") << env.GetRuntimeMajorVersion() << oendl;
    ocout << OCI_Char("Server major    version : ") << con.GetServerMajorVersion() << oendl;
    ocout << OCI_Char("Server minor    version : ") << con.GetServerMinorVersion() << oendl;
    ocout << OCI_Char("Server revision version : ") << con.GetServerRevisionVersion() << oendl;
    ocout << OCI_Char("Connection      version : ") << static_cast<OCI_UInt32>(con.GetVersion()) << oendl;

    ocout << OCI_Char("\n>>>>> SERVER VERSION BANNER \n\n");
    ocout << con.GetServerVersion() << oendl << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* execute_ddl
* --------------------------------------------------------------------------------------------- */

void execute_ddl(String sql)
{
    try
    {
        Statement st(con);
        st.Execute(sql);
    }
    catch (const Exception &ex)
    {
        switch (ex.GetCategory().GetValue())
        {
            case Exception::OracleError:
                ocout << OCI_Char("Oracle Error => ");
                break;
            case Exception::JsonError:
                ocout << OCI_Char("JSON Error => ");
                break;
            case Exception::OcilibError:
                ocout << OCI_Char("OCILIB Error => ");
                break;
            default:
                ocout << OCI_Char("Unknown Error => ");
                break;
        }

        ocout << ex.what() << oendl;
    }
}

/* --------------------------------------------------------------------------------------------- *
* create_tables
* --------------------------------------------------------------------------------------------- */

void create_tables(void)
{
    ocout << OCI_Char("\n>>>>> CREATE TABLES FOR DEMO \n\n");

    /* create types for the demo */
    execute_ddl(OCI_Char("create type type_t as OBJECT (id int, name varchar2(50))"));

    execute_ddl(OCI_Char("create type test_t as object ")
                OCI_Char("( ")
                OCI_Char("    val_int  number, ")
                OCI_Char("    val_flt  float, ")
                OCI_Char("    val_dbl  float, ")
                OCI_Char("    val_str  varchar2(30), ")
                OCI_Char("    val_date date, ")
                OCI_Char("    val_lob  clob, ")
                OCI_Char("    val_file bfile, ")
                OCI_Char("    val_obj  type_t, ")
                OCI_Char("    val_raw  raw(10) ")
                OCI_Char(")"));

    execute_ddl(OCI_Char("create type t_tab1_emp as VARRAY(100) of varchar2(50)"));

    execute_ddl(OCI_Char("create type t_tab2_emp as table of varchar2(50)"));

    /* create table for the demo */
    execute_ddl(OCI_Char("create table test_fetch(code int, article ")
                OCI_Char("varchar2(30), price float, creation date)"));

    execute_ddl(OCI_Char("create table test_long_raw(code int, content long raw)"));

    execute_ddl(OCI_Char("create table test_long_str(code int, content long)"));

    execute_ddl(OCI_Char("create table test_lob(code int, content clob)"));

    execute_ddl(OCI_Char("create table test_object(val test_t)"));

    execute_ddl(OCI_Char("create table test_table_obj of type_t"));

    execute_ddl(OCI_Char("create table test_array ")
                OCI_Char("( ")
                OCI_Char("    val_int  number, ")
                OCI_Char("    val_dbl  float, ")
                OCI_Char("    val_flt  float, ")
                OCI_Char("    val_str  varchar2(30), ")
                OCI_Char("    val_date date, ")
                OCI_Char("    val_lob  clob, ")
                OCI_Char("    val_file bfile ")
                OCI_Char(")")
                );

    execute_ddl(OCI_Char("create table test_coll_varray ")
                OCI_Char("( ")
                OCI_Char("    departement number, ")
                OCI_Char("    employees   t_tab1_emp ")
                OCI_Char(")")
                );

    execute_ddl(OCI_Char("create table test_coll_nested ")
                OCI_Char("( ")
                OCI_Char("    departement number, ")
                OCI_Char("    employees   t_tab2_emp ")
                OCI_Char(") nested table employees store as test_table_emp")
                );

    execute_ddl(OCI_Char("create table test_directpath(val_int number(8,4), ")
                OCI_Char(" val_str varchar2(30), val_date date)"));

    execute_ddl(OCI_Char("create type test_num_coll_t as varray(10) of number"));

    execute_ddl(OCI_Char("create type test_num_t as object (value number)"));

    execute_ddl(OCI_Char("create table test_number (value number)"));

    /* insert data into the demo tables */
    execute_ddl(OCI_Char("insert into test_fetch ")
                OCI_Char("(code, article, price, creation) ")
                OCI_Char("values (1, 'shoes', 3.14, to_date('1978-12-23', 'YYYY-MM-DD'))"));

    execute_ddl(OCI_Char("insert into test_fetch ")
                OCI_Char("(code, article, price, creation) ")
                OCI_Char("values (2, 'shirt', 5.99, to_date('1999-09-12', 'YYYY-MM-DD'))"));

    execute_ddl(OCI_Char("insert into test_lob(code,content)  ")
                OCI_Char("values (1, EMPTY_CLOB())"));

    execute_ddl(OCI_Char("insert into test_long_str(code,content) ")
                OCI_Char("values (1, 'Rugby rocks !')"));

    execute_ddl(OCI_Char("insert into test_coll_varray(departement,employees) ")
                OCI_Char("values (1, t_tab1_emp('Peter', 'John', 'Paula', 'Gina'))"));

    execute_ddl(OCI_Char("insert into test_coll_varray(departement,employees) ")
                OCI_Char("values (2, t_tab1_emp('Ben', 'Alice', 'Joel', 'Maria'))"));

    execute_ddl(OCI_Char("insert into test_coll_nested(departement,employees) ")
                OCI_Char("values (1, t_tab2_emp('Vince', 'Richard', 'Rita', 'Sophia'))"));

    execute_ddl(OCI_Char("insert into test_coll_nested(departement,employees) ")
                OCI_Char("values (2, t_tab2_emp('Paul', 'Sarah', 'Robert', 'Zoe'))"));

    execute_ddl(OCI_Char("insert into test_table_obj values(type_t(1, 'shoes'))"));
    execute_ddl(OCI_Char("insert into test_table_obj values(type_t(2, 'pen'))"));

    execute_ddl(OCI_Char("insert into test_number values(3.14)"));
    execute_ddl(OCI_Char("insert into test_number values(5.28)"));

    con.Commit();
}

/* --------------------------------------------------------------------------------------------- *
* drop_tables
* --------------------------------------------------------------------------------------------- */

void drop_tables(void)
{
    ocout << OCI_Char("\n>>>>> DROPPING TABLES AND TYPES \n\n");

    execute_ddl(OCI_Char("drop table test_fetch"));
    execute_ddl(OCI_Char("drop table test_long_str"));
    execute_ddl(OCI_Char("drop table test_long_raw"));
    execute_ddl(OCI_Char("drop table test_lob"));
    execute_ddl(OCI_Char("drop table test_array"));
    execute_ddl(OCI_Char("drop table test_object"));
    execute_ddl(OCI_Char("drop table test_coll_varray"));
    execute_ddl(OCI_Char("drop table test_coll_nested"));
    execute_ddl(OCI_Char("drop table test_table_obj"));
    execute_ddl(OCI_Char("drop table test_directpath"));
    execute_ddl(OCI_Char("drop table test_number"));

    execute_ddl(OCI_Char("drop type test_t"));
    execute_ddl(OCI_Char("drop type type_t"));
    execute_ddl(OCI_Char("drop type t_tab1_emp"));
    execute_ddl(OCI_Char("drop type t_tab2_emp"));
    execute_ddl(OCI_Char("drop type test_num_coll_t"));
    execute_ddl(OCI_Char("drop type test_num_t"));

}

/* --------------------------------------------------------------------------------------------- *
* test_fetch
* --------------------------------------------------------------------------------------------- */

void test_fetch(void)
{
    ocout << OCI_Char("\n>>>>> SIMPLE TEST FETCH WITH META DATA\n\n");

    Statement st(con);
    st.Execute(OCI_Char("select * from test_fetch"));

    Resultset rs = st.GetResultset();
    UInt32    colIndex = 0;
    for (auto&& col : rs.Columns())
    {
        ocout << OCI_Char("> Field : #") << ++colIndex << OCI_Char(" - Name : ") << col.GetName() << oendl;
    }

    ocout << oendl;

    for (auto&& row : rs.Rows())
    {
        PrintProductFromQuery(rs);
        (void)row;
    }

    ocout << oendl << rs.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_fetch_translate
* --------------------------------------------------------------------------------------------- */

void test_fetch_translate(void)
{
    ocout << OCI_Char("\n>>>>> SIMPLE TEST FETCH  WITH ROW TRANSLATION TO USER TYPE \n\n");

    Statement st(con);
    st.Execute(OCI_Char("select * from test_fetch"));

    Resultset rs = st.GetResultset();

    ocout << oendl;

    for (auto&& row : rs.Rows())
    {
        Product p;

        if (rs.Get(p, FillProductFromQuery))
        {
            PrintProductFromObject(p);
        }
        (void)row;
    }

    ocout << oendl << rs.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_foreach
* --------------------------------------------------------------------------------------------- */

void test_foreach(void)
{
    ocout << OCI_Char("\n>>>>> FOREACH FETCH\n\n");

    Statement st(con);
    st.Execute(OCI_Char("select * from test_fetch"), PrintProductFromQuery);
}

/* --------------------------------------------------------------------------------------------- *
* test_foreach_translate
* --------------------------------------------------------------------------------------------- */

void test_foreach_translate(void)
{
    ocout << OCI_Char("\n>>>>> FOREACH FETCH WITH TRANSLATION\n\n");

    Statement st(con);
    st.Execute(OCI_Char("select * from test_fetch"), PrintProductFromObject, CreateProductFromQuery);
}

/* --------------------------------------------------------------------------------------------- *
* test_bind1
* --------------------------------------------------------------------------------------------- */

void test_bind1(void)
{
    OCI_UInt32 code = 1, count = 0;

    ocout << OCI_Char("\n>>>>> TEST BINDING \n\n");

    Statement st(con);
    st.Prepare(OCI_Char("select * from test_fetch where code = :code"));
    st.Bind(OCI_Char(":code"), code, BindInfo::In);
    count = st.ExecutePrepared(PrintProductFromObject, CreateProductFromQuery);

    ocout << oendl << count << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_bind2
* --------------------------------------------------------------------------------------------- */

void test_bind2(void)
{
    ocout << OCI_Char("\n>>>>> SINGLE BINDING \n\n");

    Statement st(con);
    st.Prepare(OCI_Char("insert into test_array ")
               OCI_Char("( ")
               OCI_Char("   val_int,  val_dbl, val_flt, val_str, val_date, ")
               OCI_Char("   val_lob, val_file ")
               OCI_Char(") ")
               OCI_Char("values ")
               OCI_Char("( ")
               OCI_Char("   :val_int, :val_dbl, :val_flt, :val_str, :val_date, ")
               OCI_Char("   :val_lob, :val_file ")
               OCI_Char(") "));

    /* create objects and set values */

    TestArray t;

    t.val_date = Date::SysDate(env);
    t.val_int = 1;
    t.val_dbl = 3.14;
    t.val_flt = 3.14f;
    t.val_str = OCI_Char("Name00");
    t.val_lob = Clob(con);
    t.val_file = File(con);

    t.val_lob.Write(OCI_Char("lob value00"));
    t.val_file.SetInfos(OCI_Char("mydir"), OCI_Char("file00.txt"));

    /* bind scalar C types arrays */

    st.Bind(OCI_Char(":val_int"), t.val_int, BindInfo::In);
    st.Bind(OCI_Char(":val_dbl"), t.val_dbl, BindInfo::In);
    st.Bind(OCI_Char(":val_flt"), t.val_flt, BindInfo::In);
    st.Bind(OCI_Char(":val_str"), t.val_str, static_cast<OCI_UInt32>(t.val_str.size()), BindInfo::In);

    /* bind oracle types arrays */

    st.Bind(OCI_Char(":val_date"), t.val_date, BindInfo::In);
    st.Bind(OCI_Char(":val_lob"), t.val_lob, BindInfo::In);
    st.Bind(OCI_Char(":val_file"), t.val_file, BindInfo::In);

    /* do insert */

    st.ExecutePrepared();
    con.Commit();

    ocout << oendl << st.GetAffectedRows() << OCI_Char(" row(s) inserted") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_piecewise_insert
* --------------------------------------------------------------------------------------------- */

void test_piecewise_insert(void)
{
    ocout << OCI_Char("\n>>>>> TEST PIECEWISE INSERTING\n\n");

    std::ifstream file(OCI_SHARED_LIB, std::ios::in | std::ios::binary | std::ios::ate);
    if (file.is_open())
    {
        OCI_Size size = static_cast<OCI_Size>(file.tellg());
        file.seekg(0, std::ios::beg);
        ocout << oendl << size << OCI_Char(" bytes to write") << oendl;

        Statement st(con);
        Blong     lg(st);
        st.Prepare(OCI_Char("insert into test_long_raw(code, content) values (1, :data)"));
        st.SetPieceSize(static_cast<OCI_UInt32>(size));
        st.Bind(OCI_Char(":data"), lg, static_cast<OCI_UInt32>(size), BindInfo::In);
        st.ExecutePrepared();

        unsigned char *strBuffer = new unsigned char[size];
        file.read(reinterpret_cast<char *>(strBuffer), size);
        lg.Write(Raw(strBuffer, strBuffer + size));

        delete[] strBuffer;

        ocout << oendl << lg.GetLength() << OCI_Char(" bytes written") << oendl;

        file.close();
        con.Commit();
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_piecewise_fetch
* --------------------------------------------------------------------------------------------- */

void test_piecewise_fetch(void)
{
    ocout << OCI_Char("\n>>>>> TEST PIECEWISE FETCHING\n\n");

    Statement st(con);
    st.Execute(OCI_Char("select content from test_long_raw where code = 1"));

    Resultset rs1 = st.GetResultset();
    for (auto&& row1 : rs1.Rows())
    {
        Blong lg = row1.Get<Blong>(0);
        ocout << oendl << lg.GetLength() << OCI_Char(" bytes read") << oendl;
    }

    ocout << oendl << rs1.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;

    ocout << OCI_Char("\n>>>>> TEST LONG MAPPED TO STRING\n\n");

    st.Execute(OCI_Char("select content from test_long_str where code = 1"));
    st.SetLongMode(Statement::LongImplicit);

    Resultset rs2 = st.GetResultset();
    for (auto&& row2 : rs2.Rows())
    {
        String str = row2.Get<String>(0);

        ocout << str << oendl;
        ocout << str.size() << OCI_Char(" bytes read") << oendl;
    }

    ocout << oendl << rs2.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_lob
* --------------------------------------------------------------------------------------------- */

void test_lob(void)
{
    ocout << OCI_Char("\n>>>>> TEST LOB MANIPULATION\n\n");

    Statement st(con);
    st.Execute(OCI_Char("select code, content from test_lob where code=1 for update"));

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Clob clob = row.Get<Clob>(1);

        clob.Write(OCI_Char("today, "));
        clob.Append(OCI_Char("i'm going to the cinema ! "));
        clob.Seek(SeekSet, 0);

        ocout << OCI_Char("> code : ") << row.Get<OCI_Int32>(0) << OCI_Char(", content : ") << clob.Read(SizeString) << oendl;
    }

    con.Commit();

    ocout << oendl << rs.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_nested_table
* --------------------------------------------------------------------------------------------- */

void test_nested_table(void)
{
    ocout << OCI_Char("\n>>>>> TEST NESTED TABLE \n\n");

    Statement st(con);
    st.Execute(OCI_Char("select article, cursor(select sysdate from dual) from test_fetch"));

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Statement st2 = row.Get<Statement>(1);
        Resultset rs2 = st2.GetResultset();
        for (auto&& row2 : rs2.Rows())
        {
            ocout << OCI_Char("Article : ") << row.Get<String>(0) << OCI_Char(", Date : ") << row2.Get<String>(0) << oendl;
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_ref_cursor
* --------------------------------------------------------------------------------------------- */

void test_ref_cursor(void)
{
    ocout << OCI_Char("\n>>>>> TEST REF CURSOR  \n\n");

    Statement stBind(con);

    Statement st(con);
    st.Prepare(OCI_Char("begin open :c for select * from test_fetch; end;"));
    st.Bind(OCI_Char(":c"), stBind, BindInfo::Out);
    st.ExecutePrepared();

    Resultset rs = stBind.GetResultset();
    for (auto&& row : rs.Rows())
    {
        PrintProductFromQuery(rs);
        (void)row;
    }

    ocout << oendl << rs.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_plsql
* --------------------------------------------------------------------------------------------- */

void test_plsql(void)
{
    ocout << OCI_Char("\n>>>>> TEST PL/SQL OUTPUT BIND\n\n");

    OCI_Int32 res = 0;
    Statement st(con);

    st.Prepare(OCI_Char("begin :res := trunc(sysdate+1)-trunc(sysdate-1); end;"));
    st.Bind(OCI_Char(":res"), res, BindInfo::Out);
    st.ExecutePrepared();
    ocout << OCI_Char("PL/SQL : trunc(sysdate+1)-trunc(sysdate-1)") << oendl;
    ocout << OCI_Char("Result : ") << res << oendl;

#ifndef OCI_CHARSET_MBCS
    /* Oracle 8i has some troubles with SERVER OUTPUT in wide builds */
    if (env.GetRuntimeVersion() < Oracle9iR1)
        return;
#endif

    ocout << OCI_Char("\n>>>>> TEST PL/SQL SERVER OUTPUT\n\n");

    /* server output */

    con.EnableServerOutput(32000, 5, 255);

    st.Execute(OCI_Char("begin ")
               OCI_Char("   dbms_output.put_line('First  line'); ")
               OCI_Char("   dbms_output.put_line('Second line'); ")
               OCI_Char("   dbms_output.put_line('Third  line'); ")
               OCI_Char("end;")
               );

    String line;
    while (con.GetServerOutput(line))
    {
        ocout << line << oendl;
    }

    con.DisableServerOutput();
}

/* --------------------------------------------------------------------------------------------- *
* test_dates
* --------------------------------------------------------------------------------------------- */

void test_dates(void)
{
    ocout << OCI_Char("\n>>>>> TEST DATETIME MANIPULATION\n\n");

    Date date(env, OCI_Char("1978-04-13"));
    ocout << date << oendl;

    ocout << Date::SysDate(env) << oendl;

    date.AddDays(5);
    date.AddMonths(2);

    ocout << OCI_Char("Date + 5 days and 2 months is ") << date << oendl;
    ocout << OCI_Char("Last day of the month : ") << date.LastDay() << oendl;
    ocout << OCI_Char("Number of days until the end of the months : ") << date.LastDay().DaysBetween(date) << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_timestamp
* --------------------------------------------------------------------------------------------- */

void test_timestamp(void)
{
    OCI_UInt32 version = env.GetRuntimeVersion();

#ifndef OCI_CHARSET_MBCS

    /* Oracle 9i has some troubles with formatting Intervals/timestamps in
    an UTF16 context... */

    if ((version >= Oracle9iR1) || (version < Oracle10gR1))
        return;
#endif

    if (version >= Oracle9iR1)
    {
        ocout << OCI_Char("\n>>>>> TEST TIMESTAMP\n\n");

        Timestamp tm = Timestamp::SysTimestamp(env);

        ocout << OCI_Char("Current timestamp: ") << tm << oendl;

        /* intervals raw oci functions have some troubles with Oracle 9i. So let's
        use it for the demo only if we're using 10g or above */

        if (version >= Oracle10gR1)
        {
            ocout << OCI_Char("\n>>>>> TEST INTERVAL \n\n");

            Interval itv(env, Interval::DaySecond);
            itv.SetDaySecond(1, 1, 1, 1, 0);
            tm += itv;
            ocout << OCI_Char("Current timestamp + Interval: ") << tm << oendl;
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_describe
* --------------------------------------------------------------------------------------------- */

void test_describe(void)
{
    ocout << OCI_Char("\n>>>>> TEST DESCRIBING TABLE \n\n");
    ocout << OCI_Char("Column Name         Type                ") << oendl;
    ocout << OCI_Char("----------------------------------------") << oendl;
    ocout << std::setiosflags(std::ios::left);

    TypeInfo table(con, OCI_Char("test_fetch"), TypeInfo::Table);

    for (auto&& col : table.Columns())
    {

        ocout << std::setw(20) << col.GetName().c_str()
              << std::setw(20) << col.GetFullSQLType().c_str()
              << oendl;
    }

    /* TEST DESCRIBING TYPE ------------------------------------------------- */

    ocout << OCI_Char("\n>>>>> TEST DESCRIBING TYPE \n\n");
    ocout << OCI_Char("Column Name         Type                ") << oendl;
    ocout << OCI_Char("----------------------------------------") << oendl;
    ocout << std::setiosflags(std::ios::left);

    TypeInfo type(con, OCI_Char("test_t"), TypeInfo::Type);

    for (auto&& col : type.Columns())
    {

        ocout << std::setw(20) << col.GetName().c_str()
              << std::setw(20) << col.GetFullSQLType().c_str()
              << oendl;
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_returning
* --------------------------------------------------------------------------------------------- */

void test_returning(void)
{
    ocout << OCI_Char("\n>>>>> TEST RETURNING CLAUSE \n\n");

    Statement st(con);
    st.Prepare(OCI_Char("update test_lob set code = code + 1 returning code, content into :i, :l"));
    st.Register<OCI_Int32>(OCI_Char(":i"));
    st.Register<Clob>(OCI_Char(":l"));
    st.ExecutePrepared();

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Clob clob = row.Get<Clob>(1);
        clob.Append(OCI_Char("(modified)"));
        clob.Seek(SeekSet, 0);

        ocout << OCI_Char("> code : ") << row.Get<OCI_Int32>(0) << OCI_Char(" - ") << clob.Read(static_cast<OCI_UInt32>(clob.GetLength())) << oendl;
    }

    con.Commit();

    ocout << oendl << rs.GetRowCount() << OCI_Char(" row(s) fetched") << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_returning_array
* --------------------------------------------------------------------------------------------- */

void test_returning_array(void)
{
    ocout << OCI_Char("\n>>>>> TEST ARRAY BINDING WITH RETURNING CLAUSE \n\n");

    std::vector<OCI_Int32>  tab_int;
    std::vector<OCI_Double> tab_dbl;
    std::vector<OCI_Float>  tab_flt;
    std::vector<String>     tab_str;
    std::vector<Date>       tab_date;
    std::vector<Clob>       tab_lob;
    std::vector<File>       tab_file;

    for (OCI_Int32 i = 0; i < ElemCount; ++i)
    {
        tab_int.push_back(i + 1);
        tab_dbl.push_back(3.14*static_cast<OCI_Double>(i + 1));
        tab_flt.push_back(3.14f*static_cast<OCI_Float>(i + 1));

        String str;
        str += OCI_Char("Name");
        str += static_cast<String::value_type>((i + 1) + '0');
        tab_str.push_back(str);

        tab_date.push_back(Date::SysDate(env));

        Clob clob(con);
        clob.Write(OCI_Char("Lob value ") + str);
        tab_lob.push_back(clob);

        String fileName;
        fileName += OCI_Char("File");
        fileName += static_cast<String::value_type>((i + 1) + '0');
        File file(con, OCI_Char("Mydir"), fileName);
        tab_file.push_back(file);
    }

    Statement st(con);

    st.Prepare(OCI_Char("insert into test_array ")
               OCI_Char("( ")
               OCI_Char("   val_int,  val_dbl, val_flt, val_str, val_date, ")
               OCI_Char("   val_lob, val_file ")
               OCI_Char(") ")
               OCI_Char("values ")
               OCI_Char("( ")
               OCI_Char("   :val_int, :val_dbl, :val_flt, :val_str, :val_date, ")
               OCI_Char("   :val_lob, :val_file ")
               OCI_Char(") ")
               OCI_Char("returning")
               OCI_Char("  val_int,  val_dbl, val_flt, val_str, val_date, ")
               OCI_Char("   val_lob, val_file ")
               OCI_Char("into  ")
               OCI_Char("  :out_int, :out_dbl, :out_flt,  :out_str, :out_date, ")
               OCI_Char("   :out_lob, :out_file "));

    st.SetBindArraySize(ElemCount);

    /* bind vectors */
    st.Bind(OCI_Char(":val_int"), tab_int, BindInfo::In);
    st.Bind(OCI_Char(":val_dbl"), tab_dbl, BindInfo::In);
    st.Bind(OCI_Char(":val_flt"), tab_flt, BindInfo::In);
    st.Bind(OCI_Char(":val_date"), tab_date, BindInfo::In);
    st.Bind(OCI_Char(":val_lob"), tab_lob, BindInfo::In);
    st.Bind(OCI_Char(":val_file"), tab_file, BindInfo::In);
    st.Bind(OCI_Char(":val_str"), tab_str, 30, BindInfo::In);

    /* register output */
    st.Register<OCI_Int32    >(OCI_Char(":out_int"));
    st.Register<OCI_Double >(OCI_Char(":out_dbl"));
    st.Register<OCI_Float  >(OCI_Char(":out_flt"));
    st.Register<Date   >(OCI_Char(":out_date"));
    st.Register<Clob   >(OCI_Char(":out_lob"));
    st.Register<File   >(OCI_Char(":out_file"));
    st.Register<String>(OCI_Char(":out_str"), 30);

    st.ExecutePrepared();
    ocout << oendl << st.GetAffectedRows() << OCI_Char(" row(s) inserted") << oendl;

    OCI_Int32 rowIndex = 0;

    Resultset rs = st.GetResultset();
    while (!rs.IsNull())
    {
        for (auto&& row : rs.Rows())
        {
            ocout << OCI_Char("Row #") << ++rowIndex << OCI_Char("---------------") << oendl;

            ocout << OCI_Char(".... val_int    : ") << row.Get<OCI_Int32>(OCI_Char(":OUT_INT")) << oendl;
            ocout << OCI_Char(".... val_dbl    : ") << row.Get<OCI_Double>(OCI_Char(":OUT_DBL")) << oendl;
            ocout << OCI_Char(".... val_flt    : ") << row.Get<OCI_Float>(OCI_Char(":OUT_FLT")) << oendl;
            ocout << OCI_Char(".... val_str    : ") << row.Get<String>(OCI_Char(":OUT_STR")) << oendl;
            ocout << OCI_Char(".... val_date   : ") << row.Get<Date>(OCI_Char(":OUT_DATE")) << oendl;

            Clob clob = row.Get<Clob>(OCI_Char(":OUT_LOB"));
            ocout << OCI_Char(".... val_lob    : ") << clob.Read(SizeBuffer) << oendl;

            File file = row.Get<File>(OCI_Char(":OUT_FILE"));
            ocout << OCI_Char(".... val_file   : ") << file.GetDirectory() << OCI_Char("/") << file.GetName() << oendl;
        }

        rs = st.GetNextResultset();
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_object_insert
* --------------------------------------------------------------------------------------------- */

void test_object_insert(void)
{
    unsigned char *constData = reinterpret_cast<unsigned char*>(const_cast< char *>("0123456789"));
    Raw            rawData(constData, constData + 10);

    ocout << OCI_Char("\n>>>>> TEST OBJECT BINDING \n\n");

    Clob clob(con);
    clob.Write(OCI_Char("Lob Value"));
    File file(con, OCI_Char("mydir"), OCI_Char("myfile"));
    Date date = Date::SysDate(env);

    Object obj2(TypeInfo(con, OCI_Char("type_t"), TypeInfo::Type));

    obj2.Set<OCI_Int32>(OCI_Char("ID"), 1);
    obj2.Set<String>(OCI_Char("NAME"), OCI_Char("USB KEY 2go"));

    Object obj1(TypeInfo(con, OCI_Char("test_t"), TypeInfo::Type));

    obj1.Set<OCI_Int32>(OCI_Char("VAL_INT"), 1);
    obj1.Set<OCI_Double>(OCI_Char("VAL_DBL"), 3.14);
    obj1.Set<OCI_Float>(OCI_Char("VAL_FLT"), static_cast<OCI_Float>(3.14));
    obj1.Set<String>(OCI_Char("VAL_STR"), OCI_Char("USB KEY 2go"));
    obj1.Set<Raw>(OCI_Char("VAL_RAW"), rawData);
    obj1.Set<Date>(OCI_Char("VAL_DATE"), date);
    obj1.Set<Object>(OCI_Char("VAL_OBJ"), obj2);
    obj1.Set<Clob>(OCI_Char("VAL_LOB"), clob);
    obj1.Set<File>(OCI_Char("VAL_FILE"), file);

    Statement st(con);
    st.Prepare(OCI_Char("insert into test_object values(:obj)"));
    st.Bind(OCI_Char(":obj"), obj1, BindInfo::In);
    st.ExecutePrepared();

    ocout << OCI_Char("Rows inserted :  ") << st.GetAffectedRows() << oendl;

    con.Commit();
}

/* --------------------------------------------------------------------------------------------- *
* test_object_fetch
* --------------------------------------------------------------------------------------------- */

void test_object_fetch(void)
{
    ocout << OCI_Char("\n>>>>> TEST OBJECT FETCHING \n\n");

    Statement st(con);
    st.Execute(OCI_Char("select val from test_object for update"));

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Object obj = row.Get<Object>(0);

        ocout << OCI_Char(".... val_int      : ") << obj.Get<OCI_Int32>(OCI_Char("VAL_INT")) << oendl;
        ocout << OCI_Char(".... val_dbl      : ") << obj.Get<OCI_Double>(OCI_Char("VAL_DBL")) << oendl;
        ocout << OCI_Char(".... val_flt      : ") << obj.Get<OCI_Float>(OCI_Char("VAL_FLT")) << oendl;
        ocout << OCI_Char(".... val_str      : ") << obj.Get<String>(OCI_Char("VAL_STR")) << oendl;
        ocout << OCI_Char(".... val_date     : ") << obj.Get<Date>(OCI_Char("VAL_DATE")) << oendl;

        Clob clob = obj.Get<Clob>(OCI_Char("VAL_LOB"));
        ocout << OCI_Char(".... val_lob      : ") << clob.Read(SizeBuffer) << oendl;

        File file = obj.Get<File>(OCI_Char("VAL_FILE"));
        ocout << OCI_Char(".... val_file     : ") << file.GetDirectory() << OCI_Char("/") << file.GetName() << oendl;

        Raw raw = obj.Get<Raw>(OCI_Char("VAL_RAW"));
        raw.push_back(0);
        ocout << OCI_Char(".... val_raw      : ") << reinterpret_cast<char*>(raw.data()) << oendl;

        Object obj2 = obj.Get<Object>(OCI_Char("VAL_OBJ"));
        ocout << OCI_Char(".... val_obj.code : ") << obj2.Get<OCI_Int32>(OCI_Char("ID")) << oendl;
        ocout << OCI_Char(".... val_obj.name : ") << obj2.Get<String>(OCI_Char("NAME")) << oendl;
    }

    con.Commit();

    ocout << OCI_Char("\n>>>>> TEST OBJECT FETCHING  AS STRING \n\n");

    st.Execute(OCI_Char("select val from test_object"));

    rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        ocout << row.Get<Object>(0) << oendl;
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_scrollable_cursor
* --------------------------------------------------------------------------------------------- */

void test_scrollable_cursor(void)
{
    if (env.GetRuntimeVersion() > Oracle9iR1)
    {
        ocout << OCI_Char("\n>>>>> TEST SCROLLABLE CURSORS \n\n");

        Statement st(con);

        st.SetFetchMode(Statement::FetchScrollable);
        st.Execute(OCI_Char("select table_name from user_tables where ")
                   OCI_Char("table_name like 'TEST_%' order by table_name"));

        Resultset rs = st.GetResultset();

        rs.Last();
        ocout << OCI_Char("Total rows : ") << rs.GetRowCount() << oendl;

        ocout << OCI_Char("... Go to row 1\n");
        rs.First();
        ocout << OCI_Char("table ") << rs.Rows()[0].Get<String>(0) << oendl;

        ocout << OCI_Char("... Enumerate from row 2 to row ") << rs.GetRowCount() << OCI_Char(" ") << oendl;
        for (auto&& row : rs.Rows())
        {
            ocout << OCI_Char("table ") << row.Get<String>(0) << oendl;
        }

        ocout << OCI_Char("... Enumerate from row ") << rs.GetRowCount() - 1 << OCI_Char(" back to row 1") << oendl;
        while (rs.Prev())
        {
            ocout << OCI_Char("table ") << rs.Rows()[rs.GetCurrentRow()].Get<String>(0) << oendl;
        }

        ocout << OCI_Char("... Go to the 3th row") << oendl;
        ocout << OCI_Char("table ") << rs.Rows()[2].Get<String>(0) << oendl;

        ocout << OCI_Char("... Fetch the next 2 rows") << oendl;
        for (auto&& row : rs.Rows())
        {
            ocout << OCI_Char("table ") << row.Get<String>(0) << oendl;
            if (rs.GetCurrentRow() >= 5)
            {
                break;
            }
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_collection
* --------------------------------------------------------------------------------------------- */
void test_collection(void)
{
    ocout << OCI_Char("\n>>>>> TEST VARRAY BINDING WITH ITERATOR \n\n");

    OCI_Int32 i = 1;

    Statement          st(con);
    TypeInfo           type(con, OCI_Char("T_TAB1_EMP"), TypeInfo::Type);
    Collection<String> coll(type);

    st.Prepare(OCI_Char("begin")
               OCI_Char("    select employees into :tab_emp ")
               OCI_Char("    from test_coll_varray ")
               OCI_Char("    where departement = :id; ")
               OCI_Char("end;"));

    st.Bind(OCI_Char(":tab_emp"), coll, BindInfo::Out);
    st.Bind(OCI_Char(":id"), i, BindInfo::In);
    st.ExecutePrepared();

    ocout << OCI_Char("Department ID #") << i << oendl;

    Collection<String>::iterator it1 = coll.begin();
    Collection<String>::iterator it2 = coll.end();

    for (; it1 != it2; ++it1)
    {
        ocout << OCI_Char("... Employee : ") << static_cast<String>(*it1) << oendl;
    }

    ocout << OCI_Char("\n>>>>> TEST VARRAY PRINTING \n\n");
    ocout << coll << oendl;

    ocout << OCI_Char("\n>>>>> TEST VARRAY FETCHING WITH ITERATOR \n\n");

    st.Execute(OCI_Char("SELECT * from test_coll_varray"));

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        ocout << OCI_Char("Department ID #") << row.Get<OCI_Int32>(0) << oendl;

        coll = row.Get<Collection<String> >(1);

        Collection<String>::iterator it3 = coll.begin();
        Collection<String>::iterator it4 = coll.end();

        for (; it3 != it4; ++it3)
        {
            ocout << OCI_Char("... Employee : ") << static_cast<String>(*it3) << oendl;
        }
    }

    ocout << OCI_Char("\n>>>>> TEST NESTED TABLE FETCHING WITH INDEX ACCESS \n\n");

    st.Execute(OCI_Char("SELECT * from test_coll_nested"));

    rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        ocout << OCI_Char("Department ID #") << row.Get<OCI_Int32>(0) << oendl;

        coll = row.Get<Collection<String> >(1);
        for (OCI_UInt32 index = 0, n = coll.GetSize(); index < n; ++index)
        {
            ocout << OCI_Char("... Employee : ") << static_cast<String>(coll[index]) << oendl;
        }
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_ref
* --------------------------------------------------------------------------------------------- */
void test_ref(void)
{
    ocout << OCI_Char("\n>>>>> TEST REF FETCHING \n\n");

    Statement st(con);

    st.Execute(OCI_Char("select ref(e) from test_table_obj e"));

    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Reference ref = row.Get<Reference>(0);
        Object    obj = ref.GetObject();

        ocout << obj.Get<OCI_Int32>(OCI_Char("ID")) << OCI_Char(" - ") << obj.Get<String>(OCI_Char("NAME")) << oendl;
    }

    ocout << OCI_Char("\n>>>>> TEST REF PL/SQL BINDING \n\n");

    Reference ref(TypeInfo(con, OCI_Char("type_t"), TypeInfo::Type));

    st.Prepare(OCI_Char("begin ")
               OCI_Char("  select ref(e) into :r from test_table_obj e where e.id = 1; ")
               OCI_Char("end; "));

    st.Bind(OCI_Char(":r"), ref, BindInfo::Out);
    st.ExecutePrepared();

    Object obj = ref.GetObject();
    ocout << obj.Get<OCI_Int32>(OCI_Char("ID")) << OCI_Char(" - ") << obj.Get<String>(OCI_Char("NAME")) << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_directpath
* --------------------------------------------------------------------------------------------- */

void test_directpath(void)
{
    /* Some OCI Direct path function fails (segfault) if the OCI version of the
    client is different than the server one.
    It happens with OCI 8i and 9i client. Apparently Oracle 10g and 11g seems to
    have fixed these problems.
    Anyway, we run this test case only if the major versions of client and server
    match
    */
    /* if (env.GetRuntimeMajorVersion() == con.GetServerMajorVersion()) */
    {
        /* commit any previous pending modifications */

        con.Commit();

        ocout << OCI_Char("\n>>>>> TEST DIRECT PATH (10 loads of 100 rows) \n\n");

        OCI_Int32 n = DirPathLoadSize;

        DirectPath dp(TypeInfo(con, OCI_Char("test_directpath"), TypeInfo::Table), DirPathColumnCount, n);

        /* optional attributes to set */

        dp.SetBufferSize(DirPathBufferSize);
        dp.SetNoLog(true);
        dp.SetParallel(true);

        /* describe the target table */

        dp.SetColumn(0, OCI_Char("VAL_INT"), DirPathSizeColumn1);
        dp.SetColumn(1, OCI_Char("VAL_STR"), DirPathSizeColumn2);
        dp.SetColumn(2, OCI_Char("VAL_DATE"), DirPathSizeColumn3, OCI_Char("YYYYMMDD"));

        /* prepare the load */

        dp.Prepare();

        n = dp.GetMaxRows();

        for (OCI_Int32 i = 0; i < DirPathLoadCount; ++i)
        {
            dp.Reset();

            for (OCI_Int32 j = 0; j < n; ++j)
            {
                oostringstream val1, val2, val3;

                /* fill test values */

                val1 << std::setfill(OCI_Char('0')) << std::setw(4) << j + (i * DirPathLoadCount);
                val2 << OCI_Char("value ") << std::setfill(OCI_Char('0')) << std::setw(5) << j + (i * DirPathLoadCount);
                val3 << std::setfill(OCI_Char('0')) << std::setw(2) << (j % 23) + 1 + 2000 << std::setw(2) << (j % 11) + 1 << (j % 23) + 1;

                dp.SetEntry(j, 0, val1.str());
                dp.SetEntry(j, 1, val2.str());
                dp.SetEntry(j, 2, val3.str());
            }

            /* load data to the server */
            dp.Convert();
            dp.Load();
        }

        /* commits changes */

        dp.Finish();

        ocout << std::setw(4) << dp.GetRowCount() << OCI_Char(" row(s) loaded") << oendl;
    }
}

/* --------------------------------------------------------------------------------------------- *
* test_bigint
* --------------------------------------------------------------------------------------------- */

void test_bigint(void)
{
    OCI_Int64 value1 = 12345, value2 = 0;

    ocout << OCI_Char("\n>>>>> TEST BINDING BIG INT \n\n");

    Statement st(con);

    st.Prepare(OCI_Char("begin :value2 := :value1 * :value1; end;"));
    st.Bind(OCI_Char(":value1"), value1, BindInfo::In);
    st.Bind(OCI_Char(":value2"), value2, BindInfo::Out);
    st.ExecutePrepared();

    ocout << value1 << " * " << value1 << " = " << value2 << oendl;
}

/* --------------------------------------------------------------------------------------------- *
* test_number
* --------------------------------------------------------------------------------------------- */

void test_number()
{
    ocout << OCI_Char("\n>>>>> TEST ORACLE NUMBER \n\n");

    TypeInfo           tc(con, OCI_Char("test_num_coll_t"), TypeInfo::Type);
    TypeInfo           to(con, OCI_Char("test_num_t"), TypeInfo::Type);
    Collection<Number> cl(tc);
    Object             ob(to);
    Number             nm;

    Statement st(con);

    /* Testing fetching numbers (as number and using implicit conversion number to string) */
    st.Execute(OCI_Char("select value from test_number"));
    Resultset rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        Number num = row.Get<Number>(0);
        String str = row.Get<String>(0);

        ocout << str << " - " << num << oendl;
    }

    /* Testing binding external single number */
    nm = Number(env, OCI_Char("1234.4321"));
    st.Prepare(OCI_Char("begin :1 := :1 *2 ; end;"));
    st.Bind(OCI_Char(":1"), nm, BindInfo::InOut);
    st.ExecutePrepared();
    ocout << nm << oendl;

    /* Testing registering number for a returning into statement */
    st.Prepare(OCI_Char("update test_number set value  = value *2 returning value into :1"));
    st.Register<Number>(OCI_Char(":1"));
    st.ExecutePrepared();
    rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        ocout << row.Get<String>(0) << oendl;
    }

    /* testing Collections */
    cl.Append(Number(env, OCI_Char("1111.2222")));
    cl.Append(Number(env, OCI_Char("3333.4444")));

    Collection<Number>::iterator it1 = cl.begin();
    Collection<Number>::iterator it2 = cl.end();

    for (; it1 != it2; ++it1)
    {
        ocout << static_cast<Number>(*it1) << oendl;
    }

    /* Testing objects */
    nm = Number(env, OCI_Char("5555.6666"));
    ocout << nm << oendl;
    ob.Set(OCI_Char("value"), nm);
    ocout << ob.Get<Number>(OCI_Char("value")) << oendl;

    /* Testing fetching infinite values to string */
    st.Execute(OCI_Char("SELECT utl_raw.cast_to_number('FF65'), utl_raw.cast_to_number('00') from dual"));
    rs = st.GetResultset();
    for (auto&& row : rs.Rows())
    {
        ocout << OCI_Char("pos infinite = ") << row.Get<String>(0) << oendl;
        ocout << OCI_Char("neg infinite = ") << row.Get<String>(1) << oendl;
    }
}