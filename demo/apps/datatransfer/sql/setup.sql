-- datatransfer demo/test table
begin execute immediate 'drop table xfer_test'; exception when others then null; end;
/
create table xfer_test (
    id        number(10)    not null,
    name      varchar2(100),
    salary    number(10,2),
    hired     date,
    last_seen timestamp,
    notes     varchar2(500)
)
/
insert into xfer_test values (1, 'Alice', 75000.50, date '2020-01-15', timestamp '2024-05-01 10:30:00', 'first row')
/
insert into xfer_test values (2, 'Bob', null, date '2021-06-30', null, null)
/
insert into xfer_test values (3, 'Chloé', 62000, date '2019-11-20', timestamp '2024-05-02 14:00:00.123456', 'accents: éèê')
/
commit
/
exit
