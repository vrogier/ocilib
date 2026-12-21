@defgroup OcilibCApiDataTypes Data types
@{

| DATABASE TYPE | VERSION | C API TYPE | C API SUBTYPE | C++ API | C++ API SUBTYPE |
|---|---|---|---|---|---|
| PL/SQL BOOLEAN | 12c | OCI_Boolean |  | bool |  |
| SQL BOOLEAN | 23ai | OCI_Boolean |  | bool |  |
| NUMBER | 7.x | OCI_Int16 |  | ocilib::Int16 |  |
| NUMBER | 7.x | OCI_UInt16 |  | ocilib::UInt16 |  |
| NUMBER | 7.x | OCI_Int32 |  | ocilib::Int32 |  |
| NUMBER | 7.x | OCI_UInt32 |  | ocilib::UInt32 |  |
| NUMBER | 7.x | OCI_Int64 |  | ocilib::Int64 |  |
| NUMBER | 7.x | OCI_UInt64 |  | ocilib::UInt64 |  |
| NUMBER | 7.x | OCI_Float |  | ocilib::Float |  |
| NUMBER | 7.x | OCI_Double |  | ocilib::Double |  |
| FLOAT | 7.x | OCI_Double |  | ocilib::Double |  |
| BINARY FLOAT | 10g | OCI_Float |  | ocilib::Float |  |
| BINARY DOUBLE | 10g | OCI_Double |  | ocilib::Double |  |
| NUMBER | 7.x | OCI_Number * |  | ocilib::Number |  |
| CHAR | 7.x | OCI_Char * |  | ocilib::String |  |
| VARCHAR | 7.x | OCI_Char * |  | ocilib::String |  |
| VARCHAR2 | 7.x | OCI_Char * |  | ocilib::String |  |
| NVARCHAR | 9i | OCI_Char * |  | ocilib::String |  |
| NVARCHAR2 | 9i | OCI_Char * |  | ocilib::String |  |
| ROWID | 7.x | OCI_Char * |  | ocilib::String |  |
| UROWID | 8i | OCI_Char * |  | ocilib::String |  |
| VARRAW | 7.x | void * |  | ocilib::Raw |  |
| RAW | 7.x | void * |  | ocilib::Raw |  |
| LONG | 7.x | OCI_Long * | OCI_CLONG | ocilib::Clong |  |
| LONG VARCHAR | 7.x | OCI_Long * | OCI_CLONG | ocilib::Clong |  |
| LONG RAW | 7.x | OCI_Long * | OCI_BLONG | ocilib::Blong |  |
| DATE | 7.x | OCI_Date * |  | ocilib::Date |  |
| TIMESTAMP | 9i | OCI_Timestamp * | OCI_TIMESTAMP | ocilib::Timestamp | NoTimeZone |
| TIMESTAMP WITH TIME ZONE | 9i | OCI_Timestamp * | OCI_TIMESTAMP_TZ | ocilib::Timestamp | WithTimeZone |
| TIMESTAMP WITH LOCAL TIME ZONE | 9i | OCI_Timestamp * | OCI_TIMESTAMP_LTZ | ocilib::Timestamp | WithLocalTimeZone |
| INTERVAL YEAR TO MONTH | 9i | OCI_Interval * | OCI_INTERVAL_YM | ocilib::Interval | YearMonth |
| INTERVAL DAY TO SECOND | 9i | OCI_Interval * | OCI_INTERVAL_DS | ocilib::Interval | DaySecond |
| Character LOB | 8.0 | OCI_Lob * | OCI_CLOB | ocilib::Clob | LobCharacter |
| National Character LOB | 8.0 | OCI_Lob * | OCI_NCLOB | ocilib::NClob | LobNationalCharacter |
| Binary LOB | 8.0 | OCI_Lob * | OCI_BLOB | ocilib::Blob | LobBinary |
| Binary FILE | 8.0 | OCI_File * | OCI_BFILE | ocilib::File |  |
| VARRAY | 8.0 | OCI_Collection * | OCI_COLL_VARRAY | ocilib::Collection<T> | Varray |
| NESTED TABLE | 8.0 | OCI_Collection * | OCI_COLL_NESTED_TABLE | ocilib::Collection<T> | NestedTable |
| PL/SQL INDEXED TABLE | 7.x | OCI_Collection * | OCI_COLL_INDEXED_TABLE | ocilib::Collection<T> | IndexedTable |
| NAMED DATATYPE (TYPE, OBJECT) | 8.0 | OCI_Object * |  | ocilib::Object |  |
| PL/SQL RECORD | 7.x | OCI_Object * |  | ocilib::Object |  |
| REF | 8.0 | OCI_Reference * |  | ocilib::Reference |  |
| XMLTYPE | 9i | OCI_XmlType * |  | ocilib::XmlType |  |
| VECTOR | 23ai | OCI_Vector * |  | ocilib::Vector |  |
| JSON | 21c | OCI_Json * |  | ocilib::Json |  |

@}
