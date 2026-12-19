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


#pragma once

#include <utility>

#include "ocilibcpp/config.hpp"
#include "ocilibcpp/core.hpp"

namespace ocilib
{
    namespace support
    {
        /**
        * @brief Internal usage.
        * Type traits mapping a C handle type to its lifecycle primitives:
        * Create (variadic forwarder), Free, Clone, Copy, Assign, and the
        * optional ownership/lifetime metadata needed for handle adoption.
        *
        * Copyable/assignable types also declare the C++ wrapper lifetime scope
        * adopted by clones and null-target copies.
        *
        * The primary template is intentionally empty: a specialization's member
        * list IS the capability matrix of the type. A member that does not exist
        * means the operation is not supported, and any use of it is a compile
        * error - never a silent runtime no-op. Every handle type used with
        * HandleHolder must have an explicit specialization, even if it only
        * carries Free(). Deliberate decisions (e.g. the OCI_XmlType no-op Free()
        * for a borrowed handle) are written where they belong.
        */
        enum class AdoptionScope
        {
            Environment,
            Connection
        };

        template<class T>
        struct HandleTypeTraits
        {
        };

        template<> struct HandleTypeTraits<OCI_AuthInfo*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::AuthInfo;
            static bool Free(OCI_AuthInfo* handle) { return OCI_AuthInfoFree(handle); }
            static OCI_AuthInfo* Clone(OCI_AuthInfo* handle) { return OCI_AuthInfoClone(handle); }
            template<class... A>
            static OCI_AuthInfo* Create(A&&... args) { return OCI_AuthInfoCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Environment*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Environment;
            static bool Free(OCI_Environment* handle) { return OCI_EnvironmentFree(handle); }
            template<class... A>
            static OCI_Environment* Create(A&&... args) { return OCI_EnvironmentCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Connection*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Connection;
            static bool Free(OCI_Connection* handle) { return OCI_ConnectionFree(handle); }
            template<class... A>
            static OCI_Connection* Create(A&&... args) { return OCI_ConnectionCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Pool*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Pool;
            static bool Free(OCI_Pool* handle) { return OCI_PoolFree(handle); }
            template<class... A>
            static OCI_Pool* Create(A&&... args) { return OCI_PoolCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Transaction*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Transaction;
            static bool Free(OCI_Transaction* handle) { return OCI_TransactionFree(handle); }
            template<class... A>
            static OCI_Transaction* Create(A&&... args) { return OCI_TransactionCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Number*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Number;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Environment;
            static bool Free(OCI_Number* handle) { return OCI_NumberFree(handle); }
            static OCI_Number* Clone(OCI_Number* handle) { return OCI_NumberClone(handle); }
            template<class... A>
            static OCI_Number* Create(A&&... args) { return OCI_NumberCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Number* dst, OCI_Number* src) { return OCI_NumberCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Date*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Date;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Environment;
            static bool Free(OCI_Date* handle) { return OCI_DateFree(handle); }
            static OCI_Date* Clone(OCI_Date* handle) { return OCI_DateClone(handle); }
            template<class... A>
            static OCI_Date* Create(A&&... args) { return OCI_DateCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Date* dst, OCI_Date* src) { return OCI_DateCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Interval*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Interval;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Environment;
            static bool Free(OCI_Interval* handle) { return OCI_IntervalFree(handle); }
            static OCI_Interval* Clone(OCI_Interval* handle) { return OCI_IntervalClone(handle); }
            template<class... A>
            static OCI_Interval* Create(A&&... args) { return OCI_IntervalCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Interval* dst, OCI_Interval* src) { return OCI_IntervalCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Timestamp*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Timestamp;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Environment;
            static bool Free(OCI_Timestamp* handle) { return OCI_TimestampFree(handle); }
            static OCI_Timestamp* Clone(OCI_Timestamp* handle) { return OCI_TimestampClone(handle); }
            template<class... A>
            static OCI_Timestamp* Create(A&&... args) { return OCI_TimestampCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Timestamp* dst, OCI_Timestamp* src) { return OCI_TimestampCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Lob*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Lob;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_Lob* handle) { return OCI_LobFree(handle); }
            static OCI_Connection* GetConnection(OCI_Lob* handle) { return OCI_LobGetConnection(handle); }
            static OCI_Lob* CreateForAssign(OCI_Lob* src) { return OCI_LobCreate(OCI_LobGetConnection(src), OCI_LobGetType(src)); }
            static bool Assign(OCI_Lob* dst, OCI_Lob* src) { return OCI_LobAssign(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Long*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Long;
            static bool Free(OCI_Long* handle) { return OCI_LongFree(handle); }
            template<class... A>
            static OCI_Long* Create(A&&... args) { return OCI_LongCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_File*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::File;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_File* handle) { return OCI_FileFree(handle); }
            static OCI_Connection* GetConnection(OCI_File* handle) { return OCI_FileGetConnection(handle); }
            static OCI_File* CreateForAssign(OCI_File* src) { return OCI_FileCreate(OCI_FileGetConnection(src), OCI_FileGetType(src)); }
            static bool Assign(OCI_File* dst, OCI_File* src) { return OCI_FileAssign(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Collection*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Collection;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_Collection* handle) { return OCI_CollectionFree(handle); }
            static OCI_Connection* GetConnection(OCI_Collection* handle)
            {
                return OCI_TypeInfoGetConnection(OCI_CollectionGetTypeInfo(handle));
            }
            static OCI_Collection* Clone(OCI_Collection* handle) { return OCI_CollectionClone(handle); }
            template<class... A>
            static OCI_Collection* Create(A&&... args) { return OCI_CollectionCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Collection* dst, OCI_Collection* src) { return OCI_CollectionCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Object*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Object;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_Object* handle) { return OCI_ObjectFree(handle); }
            static OCI_Connection* GetConnection(OCI_Object* handle)
            {
                return OCI_TypeInfoGetConnection(OCI_ObjectGetTypeInfo(handle));
            }
            static OCI_Object* Clone(OCI_Object* handle) { return OCI_ObjectClone(handle); }
            template<class... A>
            static OCI_Object* Create(A&&... args) { return OCI_ObjectCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Object* dst, OCI_Object* src) { return OCI_ObjectCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Reference*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Reference;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_Reference* handle) { return OCI_ReferenceFree(handle); }
            static OCI_Connection* GetConnection(OCI_Reference* handle)
            {
                return OCI_TypeInfoGetConnection(OCI_ReferenceGetTypeInfo(handle));
            }
            static OCI_Reference* CreateForAssign(OCI_Reference* src) { return OCI_ReferenceCreate(OCI_ReferenceGetTypeInfo(src)); }
            static bool Assign(OCI_Reference* dst, OCI_Reference* src) { return OCI_ReferenceAssign(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Vector*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Vector;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Environment;
            static bool Free(OCI_Vector* handle) { return OCI_VectorFree(handle); }
            static OCI_Vector* Clone(OCI_Vector* handle) { return OCI_VectorClone(handle); }
            template<class... A>
            static OCI_Vector* Create(A&&... args) { return OCI_VectorCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Vector* dst, OCI_Vector* src) { return OCI_VectorCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_Json*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Json;
            static constexpr bool PinnableTransient = true;
            static constexpr AdoptionScope Adoption = AdoptionScope::Connection;
            static bool Free(OCI_Json* handle) { return OCI_JsonFree(handle); }
            static OCI_Connection* GetConnection(OCI_Json* handle) { return OCI_JsonGetConnection(handle); }
            static OCI_Json* Clone(OCI_Json* handle) { return OCI_JsonClone(handle); }
            template<class... A>
            static OCI_Json* Create(A&&... args) { return OCI_JsonCreate(std::forward<A>(args)...); }
            static bool Copy(OCI_Json* dst, OCI_Json* src) { return OCI_JsonCopy(dst, src); }
        };

        template<> struct HandleTypeTraits<OCI_JsonNode*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::JsonNode;
            static bool Free(OCI_JsonNode* handle) { return OCI_JsonNodeFree(handle); }
            template<class... A>
            static OCI_JsonNode* Create(A&&... args) { return OCI_JsonNodeCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_XmlType*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::XmlType;
            static bool Free([[maybe_unused]] OCI_XmlType* handle) { return true; }
        };

        template<> struct HandleTypeTraits<OCI_Statement*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Statement;
            static bool Free(OCI_Statement* handle) { return OCI_StatementFree(handle); }
            template<class... A>
            static OCI_Statement* Create(A&&... args) { return OCI_StatementCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Subscription*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Subscription;
            static bool Free(OCI_Subscription* handle) { return OCI_SubscriptionFree(handle); }
            template<class... A>
            static OCI_Subscription* Create(A&&... args) { return OCI_SubscriptionCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Agent*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Agent;
            static bool Free(OCI_Agent* handle) { return OCI_AgentFree(handle); }
            template<class... A>
            static OCI_Agent* Create(A&&... args) { return OCI_AgentCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Message*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Message;
            static bool Free(OCI_Message* handle) { return OCI_MessageFree(handle); }
            template<class... A>
            static OCI_Message* Create(A&&... args) { return OCI_MessageCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Enqueue*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Enqueue;
            static bool Free(OCI_Enqueue* handle) { return OCI_EnqueueFree(handle); }
            template<class... A>
            static OCI_Enqueue* Create(A&&... args) { return OCI_EnqueueCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_Dequeue*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Dequeue;
            static bool Free(OCI_Dequeue* handle) { return OCI_DequeueFree(handle); }
            template<class... A>
            static OCI_Dequeue* Create(A&&... args) { return OCI_DequeueCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_DirectPath*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::DirectPath;
            static bool Free(OCI_DirectPath* handle) { return OCI_DirectPathFree(handle); }
            template<class... A>
            static OCI_DirectPath* Create(A&&... args) { return OCI_DirectPathCreate(std::forward<A>(args)...); }
        };

        /* SODA documents, collections and cursors have no single canonical
           OCI_<Type>Create entry point: they are produced by operation-specific
           factories (CreateFromText/CreateFromJson, database collection
           operations, find operations). Types with a canonical factory carry
           its variadic Create forwarder. */
        template<> struct HandleTypeTraits<OCI_SodaDatabase*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaDatabase;
            static bool Free(OCI_SodaDatabase* handle) { return OCI_SodaDatabaseFree(handle); }
            template<class... A>
            static OCI_SodaDatabase* Create(A&&... args) { return OCI_SodaDatabaseCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_ShardingKey*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::ShardingKey;
            static bool Free(OCI_ShardingKey* handle) { return OCI_ShardingKeyFree(handle); }
            template<class... A>
            static OCI_ShardingKey* Create(A&&... args) { return OCI_ShardingKeyCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_SodaCollection*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaCollection;
            static bool Free(OCI_SodaCollection* handle) { return OCI_SodaCollectionFree(handle); }
        };

        template<> struct HandleTypeTraits<OCI_SodaDocument*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaDocument;
            static bool Free(OCI_SodaDocument* handle) { return OCI_SodaDocumentFree(handle); }
        };

        template<> struct HandleTypeTraits<OCI_SodaOptions*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaOptions;
            static bool Free(OCI_SodaOptions* handle) { return OCI_SodaOptionsFree(handle); }
            template<class... A>
            static OCI_SodaOptions* Create(A&&... args) { return OCI_SodaOptionsCreate(std::forward<A>(args)...); }
        };

        template<> struct HandleTypeTraits<OCI_SodaCollectionCursor*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaCollectionCursor;
            static bool Free(OCI_SodaCollectionCursor* handle) { return OCI_SodaCollectionCursorFree(handle); }
        };

        template<> struct HandleTypeTraits<OCI_SodaDocumentCursor*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::SodaDocumentCursor;
            static bool Free(OCI_SodaDocumentCursor* handle) { return OCI_SodaDocumentCursorFree(handle); }
        };

        /* Transient and borrowed handles: destruction is owned elsewhere, so Free()
           is a deliberate no-op written out explicitly.
           - OCI_Resultset: owned by its statement
           - OCI_Column:    owned by its resultset/statement metadata
           - OCI_Bind:      owned by its statement
           - OCI_Event:     valid only for the duration of the notification callback
           - OCI_TypeInfo:  cached per connection inside the library
        */
        template<> struct HandleTypeTraits<OCI_Resultset*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Resultset;
            static bool Free([[maybe_unused]] OCI_Resultset* handle) { return true; }
        };

        template<> struct HandleTypeTraits<OCI_Column*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Column;
            static bool Free([[maybe_unused]] OCI_Column* handle) { return true; }
        };

        template<> struct HandleTypeTraits<OCI_Bind*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Bind;
            static bool Free([[maybe_unused]] OCI_Bind* handle) { return true; }
        };

        template<> struct HandleTypeTraits<OCI_Event*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::Event;
            static bool Free([[maybe_unused]] OCI_Event* handle) { return true; }
        };

        template<> struct HandleTypeTraits<OCI_TypeInfo*>
        {
            static constexpr core::HandleKind Kind = core::HandleKind::TypeInfo;
            static bool Free([[maybe_unused]] OCI_TypeInfo* handle) { return true; }
        };


        template<class T, class = void>
        struct IsPinnableTransient : std::false_type {};

        template<class T>
        struct IsPinnableTransient<T, std::void_t<decltype(HandleTypeTraits<T>::PinnableTransient)> >
            : std::bool_constant<HandleTypeTraits<T>::PinnableTransient> {};

        template<class T>
        inline constexpr bool IsPinnableTransientV = IsPinnableTransient<T>::value;

    }
}
