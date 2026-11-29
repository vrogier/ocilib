/*
 * OCILIB unit tests - proxy authentication setup (OCI_AuthInfo)
 *
 * Run as SYSDBA in the test PDB, passing the application test user
 * (OCILIB_TEST_USR) that acts as the proxy (middle tier) account:
 *
 *   sqlplus sys/<pwd>@localhost:1522/FREEPDB1 as sysdba @scripts/test_proxy_auth_setup.sql usr
 *
 * Creates (idempotent: existing objects are dropped and recreated):
 *   OCILIB_PXY_CLIENT   proxy client, CONNECT THROUGH <proxy> WITH ROLE OCILIB_PXY_ROLE, OCILIB_PXY_ROLE3
 *   OCILIB_PXY_NOGRANT  account without CONNECT THROUGH grant (negative tests, ORA-28150)
 *   OCILIB_PXY_ROLE     role authorized for proxy sessions (initial client roles tests)
 *   OCILIB_PXY_ROLE2    role granted to the client but not authorized through the proxy
 *   OCILIB_PXY_ROLE3    second authorized role (initial roles must restrict the enabled set)
 *   SELECT on V_$SESSION for <proxy> (shared session physical connection checks)
 *
 * Client accounts have no usable password: schema only accounts (NO AUTHENTICATION)
 * on 18c+, random password on older releases. They are reachable through the proxy only.
 */

whenever sqlerror exit failure rollback
set verify off feedback off serveroutput on

define proxy_user = &1

declare
    v_major number;

    procedure exec_ddl(p_ddl varchar2) is
    begin
        execute immediate p_ddl;
    end;

    procedure create_client(p_name varchar2) is
    begin
        if v_major >= 18 then
            exec_ddl('create user ' || p_name || ' no authentication');
        else
            exec_ddl('create user ' || p_name || ' identified by "'
                     || dbms_random.string('a', 20) || '9#"');
        end if;
        exec_ddl('grant create session to ' || p_name);
    end;
begin
    select to_number(substr(version, 1, instr(version, '.') - 1))
      into v_major
      from product_component_version
     where product like 'Oracle%'
       and rownum = 1;

    for u in (select username from dba_users
               where username in ('OCILIB_PXY_CLIENT', 'OCILIB_PXY_NOGRANT'))
    loop
        exec_ddl('drop user ' || u.username || ' cascade');
    end loop;

    for r in (select role from dba_roles
               where role in ('OCILIB_PXY_ROLE', 'OCILIB_PXY_ROLE2', 'OCILIB_PXY_ROLE3'))
    loop
        exec_ddl('drop role ' || r.role);
    end loop;

    create_client('OCILIB_PXY_CLIENT');
    create_client('OCILIB_PXY_NOGRANT');

    exec_ddl('create role OCILIB_PXY_ROLE');
    exec_ddl('create role OCILIB_PXY_ROLE2');
    exec_ddl('grant OCILIB_PXY_ROLE to OCILIB_PXY_CLIENT');
    exec_ddl('create role OCILIB_PXY_ROLE3');
    exec_ddl('grant OCILIB_PXY_ROLE2 to OCILIB_PXY_CLIENT');
    exec_ddl('grant OCILIB_PXY_ROLE3 to OCILIB_PXY_CLIENT');

    exec_ddl('alter user OCILIB_PXY_CLIENT grant connect through &proxy_user with role OCILIB_PXY_ROLE, OCILIB_PXY_ROLE3');

    exec_ddl('grant select on sys.v_$session to &proxy_user');

    dbms_output.put_line('proxy authentication test setup completed (Oracle ' || v_major || ')');
end;
/

set heading on feedback on
column proxy  format a20
column client format a20
column role   format a20

select proxy, client, authentication, flags from proxy_users where proxy = upper('&proxy_user');
select proxy, client, role from proxy_roles where proxy = upper('&proxy_user');

exit
