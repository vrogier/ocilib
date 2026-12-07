---
title: Appendix — C ↔ C++ API map
navtitle: API map
part: 10
---

# Appendix — C ↔ C++ API map

One row per public type; the C side shows representative functions, the C++ side the
wrapper class.

| C handle / family | C++ class | Notes |
|-------------------|-----------|-------|
| `OCI_EnvironmentCreate`/`Free`, env flags | `ocilib::Environment` | RAII; `Environment::Default/Threaded/Events` |
| `OCI_Error`, `OCI_GetLastError`, `OCI_EnvironmentSetErrorHandler` | `ocilib::Exception` | thrown by `core::Check`; same fields |
| `OCI_Connection*` create/free/ping/break/attrs | `ocilib::Connection` | `PingServer`, `IsServerAlive`, `SetTrace` |
| `OCI_Statement*`, Execute/Prepare/Parse/Describe, `OCI_StatementExecute*` | `ocilib::Statement` | `Execute`, `Prepare`, `ExecutePrepared`, `ExecuteAndGetResultset`, `GetNextResultset` |
| `OCI_Resultset*`, `OCI_ResultsetFetch*`, `OCI_ResultsetGet*` | `ocilib::Resultset` + `Row` | `Get<T>`, `GetOptional<T>`, `Rows()` range-for |
| `OCI_Column*` | `ocilib::Column` | same attribute getters + `HasJsonSchema` |
| `OCI_StatementBind*`, `OCI_StatementBind*Array`, `OCI_StatementRegister*`, `OCI_StatementAllowRebinding` | `BindInfo`, `Statement::Bind/Register`, `std::vector` binds | `Bind(name, T&, dir)` returns `BindInfo`; vectors + `SetBindArraySize` for arrays |
| `OCI_ConnectionCommit`/`Rollback`/`SetAutoCommit` | `Connection::Commit/Rollback/SetAutoCommit` | |
| `OCI_Transaction*` | `ocilib::Transaction` | `Start/Stop/Prepare/Resume/Forget` |
| `OCI_Pool*` | `ocilib::Pool` | `PoolType` Connection/Session; sharded `GetConnection` overload |
| `OCI_Date*` | `ocilib::Date` | ctor takes `Environment&` |
| `OCI_Timestamp*` | `ocilib::Timestamp` | ctor takes `Environment&` + `TimestampType` |
| `OCI_Interval*` | `ocilib::Interval` | ctor takes `Environment&` + `IntervalType` |
| `OCI_Number*` | `ocilib::Number` | templated numeric conversions |
| `OCI_Vector*` | `ocilib::Vector` | `Get<T>`/`Set<T>` typed arrays |
| `OCI_Lob*` | `ocilib::Clob`/`NClob`/`Blob` | typedefs of the `Lob<T, U>` template |
| `OCI_File*` | `ocilib::File` | BFILE wrapper; the constructor always uses `OCI_BFILE` |
| `OCI_Long*` | `ocilib::Clong`/`Blong` | typedefs of the `Long<T, U>` template; statement-owned like C |
| `OCI_XmlType*` | `ocilib::XmlType` | `ToString` |
| `OCI_Json*`/`OCI_JsonNode*` | `ocilib::Json`/`JsonNode` | `node["key"]`, `node[i]`, `GetNumeric<T>`, iterators |
| `OCI_TypeInfo*` | `ocilib::TypeInfo` | `TypeInfo::Table/View/Type` |
| `OCI_Object*` | `ocilib::Object` | `Get<T>`/`Set<T>`/`GetOptional<T>` |
| `OCI_Collection*`/`OCI_Element*`/`OCI_Iterator*` | `ocilib::Collection<T>`/`CollectionElement`/`CollectionIterator` | templated element access |
| `OCI_Reference*` | `ocilib::Reference` | `GetObject` pins |
| `OCI_Enqueue`/`OCI_Dequeue`/`OCI_Message`/`OCI_Agent`/`OCI_Queue*` | `Enqueue`, `Dequeue`, `Message`, `Agent`, `Queue`, `QueueTable` | same model as C |
| `OCI_Subscription*`/`OCI_Event*` | `Subscription`, `Event` | `Register`/`Watch`/`Unregister` |
| `OCI_DirectPath*` | `DirectPath` | same load cycle |
| `OCI_Database*` | — (no class) | admin is `Environment::StartDatabase`/`ShutdownDatabase` |
| `OCI_ShardingKey*` | `ShardingKey` | `AddColumn<T>` |
| `OCI_SodaDatabase/Coll/Doc/Options` + cursors | `SodaDatabase`, `SodaCollection`, `SodaDocument`, `SodaOptions`, `SodaDocumentCursor`, `SodaCollectionCursor` | cursors are input iterators |
| `OCI_Hash*` | — | use `std::unordered_map` |
| `OCI_Server*Output`, `OCI_ConnectionBreak`, `OCI_ConnectionPing`, `OCI_ConnectionImmediate*`, `OCI_ResultsetGetStruct`, `OCI_EnvironmentSetFormat` | `Connection::EnableServerOutput`/`GetServerOutput`, `Break`, `Ping` — mostly on `Connection`/`Statement` | `Immediate` stays C-side; `Environment::SetFormat`/`GetFormat` cover the format APIs; row materialization is `OCI_ResultsetGetStruct` in C and the parallel `Row::As`/`Rows().As` tuple API in C++ |
| `OCI_EnvironmentGetOCIRuntimeVersion`/`GetOCICompileVersion`/`GetImportMode`/`GetCharset`/`OCI_HandleGetEnvironment`/`OCI_EnvironmentEnableWarnings` | `Environment`/`core` helpers | mostly `Environment` methods/statics |
| `OCI_Connection{Enable,Disable,Get}ServerOutput` | `Connection::EnableServerOutput`/`DisableServerOutput`/`GetServerOutput` | DBMS_OUTPUT |

**Rule of thumb:** `OCI_<Type><Verb>` → `Class.Verb()`; `Create`/`Free` → ctor/dtor;
borrowed handles stay borrowed (transient acquires in C++).
