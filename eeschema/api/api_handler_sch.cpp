/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright (C) 2024 Jon Evans <jon@craftyjon.com>
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <api/api_handler_sch.h>
#include <api/api_sch_utils.h>
#include <api/api_utils.h>
#include <magic_enum.hpp>
#include <sch_commit.h>
#include <sch_edit_frame.h>
#include <wx/filename.h>
#include <richio.h>
#include <sch_io/kicad_sexpr/sch_io_kicad_sexpr.h>
#include <sch_io/kicad_sexpr/sch_io_kicad_sexpr_parser.h>
#include <sch_sheet.h>
#include <sch_symbol.h>
#include <schematic.h>
#include <project.h>
#include <tool/tool_manager.h>
#include <tools/sch_selection_tool.h>
#include <set>

#include <api/common/types/base_types.pb.h>

using namespace kiapi::common::commands;
using kiapi::common::types::CommandStatus;
using kiapi::common::types::DocumentType;
using kiapi::common::types::ItemRequestStatus;

namespace
{
ApiResponseStatus sheetError( const std::string& aMessage )
{
    ApiResponseStatus error;
    error.set_status( ApiStatusCode::AS_BAD_REQUEST );
    error.set_error_message( aMessage );
    return error;
}

std::string sheetText( SCH_EDIT_FRAME* aFrame )
{
    STRING_FORMATTER formatter;
    SCH_IO_KICAD_SEXPR io;
    io.FormatSchematicToFormatter( &formatter, aFrame->GetCurrentSheet().Last(),
                                   &aFrame->Schematic(), nullptr, true );
    return formatter.GetString();
}

bool editableSheetItem( SCH_ITEM* aItem )
{
    switch( aItem->Type() )
    {
    case SCH_SYMBOL_T:
    case SCH_LINE_T:
    case SCH_JUNCTION_T:
    case SCH_NO_CONNECT_T:
    case SCH_LABEL_T:
    case SCH_GLOBAL_LABEL_T:
    case SCH_HIER_LABEL_T:
    case SCH_TEXT_T:
    case SCH_TEXTBOX_T:
    case SCH_SHAPE_T:
    case SCH_BUS_WIRE_ENTRY_T:
    case SCH_BUS_BUS_ENTRY_T:
        return true;
    default:
        return false;
    }
}
}


HANDLER_RESULT<kiapi::schematic::types::SheetSnapshot> API_HANDLER_SCH::handleGetSheetSnapshot(
        const HANDLER_CONTEXT<kiapi::schematic::types::GetSheetSnapshot>& aCtx )
{
    if( auto busy = checkForBusy() )
        return tl::unexpected( *busy );

    auto* frame = static_cast<SCH_EDIT_FRAME*>( m_frame );
    const std::string filename = frame->GetScreen()->GetFileName().ToStdString( wxConvUTF8 );

    if( !aCtx.Request.filename().empty() && aCtx.Request.filename() != filename )
        return tl::unexpected( sheetError( "The requested sheet is not displayed" ) );

    kiapi::schematic::types::SheetSnapshot response;
    response.set_filename( filename );
    response.set_sheet_path( frame->GetCurrentSheet().Path().AsString().ToStdString() );
    response.set_project_name( frame->Schematic().Project().GetProjectName().ToStdString( wxConvUTF8 ) );

    try
    {
        response.set_schematic( sheetText( frame ) );
    }
    catch( const IO_ERROR& error )
    {
        return tl::unexpected( sheetError( error.What().ToStdString() ) );
    }

    return response;
}


HANDLER_RESULT<kiapi::schematic::types::ApplySheetItemsResponse>
API_HANDLER_SCH::handleApplySheetItems(
        const HANDLER_CONTEXT<kiapi::schematic::types::ApplySheetItems>& aCtx )
{
    if( auto busy = checkForBusy() )
        return tl::unexpected( *busy );

    // Do not interleave an independent undo transaction with an outstanding IPC commit.
    if( !m_commits.empty() )
        return tl::unexpected( sheetError( "Finish outstanding API commits before editing a sheet" ) );

    auto* frame = static_cast<SCH_EDIT_FRAME*>( m_frame );
    SCH_SCREEN* screen = frame->GetScreen();
    const auto& request = aCtx.Request;
    auto* selection = frame->GetToolManager()->GetTool<SCH_SELECTION_TOOL>();

    if( selection && selection->GetEnteredGroup() )
        return tl::unexpected( sheetError( "Exit group editing before applying an API edit" ) );

    int instanceCount = 0;
    for( const SCH_SHEET_PATH& path : frame->Schematic().Hierarchy() )
    {
        if( path.LastScreen() == screen )
            ++instanceCount;
    }

    if( instanceCount > 1 )
        return tl::unexpected( sheetError( "Editing repeated sheet instances is not supported" ) );

    if( request.filename() != screen->GetFileName().ToStdString( wxConvUTF8 )
        || request.sheet_path() != frame->GetCurrentSheet().Path().AsString().ToStdString() )
        return tl::unexpected( sheetError( "The displayed schematic sheet changed; read it again" ) );

    // Parse in a detached model. Even malformed input must never mutate the live document.
    SCHEMATIC parsed( nullptr, true );
    SCH_SHEET* parsedSheet = parsed.GetTopLevelSheet( 0 );
    SCH_SCREEN* source = parsedSheet->GetScreen();

    try
    {
        if( request.expected_schematic().empty()
            || request.expected_schematic() != sheetText( frame ) )
            return tl::unexpected( sheetError( "The schematic changed; read it again before editing" ) );

        STRING_LINE_READER reader( request.schematic(), wxS( "IPC schematic edit" ) );
        SCH_IO_KICAD_SEXPR_PARSER parser( &reader, nullptr, 0, parsedSheet );
        parser.ParseSchematic( parsedSheet );

        if( !parser.GetParseWarnings().empty() )
            return tl::unexpected( sheetError( "The proposed schematic produced parser warnings" ) );
    }
    catch( const IO_ERROR& error )
    {
        return tl::unexpected( sheetError( error.What().ToStdString() ) );
    }

    if( source->GetUuid() != screen->GetUuid() )
        return tl::unexpected( sheetError( "The schematic UUID cannot be changed" ) );

    std::map<std::string, SCH_ITEM*> existing;
    std::map<std::string, SCH_ITEM*> proposed;
    std::set<std::string> occupiedIds;

    for( const SCH_SHEET_PATH& path : frame->Schematic().Hierarchy() )
    {
        occupiedIds.insert( path.Last()->m_Uuid.AsStdString() );
        for( SCH_ITEM* item : path.LastScreen()->Items() )
        {
            occupiedIds.insert( item->m_Uuid.AsStdString() );
            item->RunOnChildren(
                    [&]( SCH_ITEM* child ) { occupiedIds.insert( child->m_Uuid.AsStdString() ); },
                    RECURSE_MODE::RECURSE );
        }
    }

    for( SCH_ITEM* item : screen->Items() )
        existing.emplace( item->m_Uuid.AsStdString(), item );

    for( SCH_ITEM* item : source->Items() )
    {
        if( !proposed.emplace( item->m_Uuid.AsStdString(), item ).second )
            return tl::unexpected( sheetError( "Duplicate item UUID in the proposed schematic" ) );
    }

    std::set<std::string> seen;
    std::vector<SCH_ITEM*> removals;
    std::vector<std::pair<SCH_ITEM*, std::unique_ptr<SCH_ITEM>>> replacements;

    // Validate the entire batch and clone all inputs before staging any live change.
    for( const std::string& id : request.remove_ids() )
    {
        auto found = existing.find( id );

        if( !seen.insert( id ).second || found == existing.end()
            || !editableSheetItem( found->second ) )
            return tl::unexpected( sheetError( "Invalid, duplicate, or unsupported removal: " + id ) );

        removals.push_back( found->second );
    }

    for( const std::string& id : request.upsert_ids() )
    {
        auto incoming = proposed.find( id );
        auto old = existing.find( id );

        if( !seen.insert( id ).second || incoming == proposed.end()
            || !editableSheetItem( incoming->second )
            || ( old == existing.end() && occupiedIds.count( id ) )
            || ( old != existing.end() && old->second->Type() != incoming->second->Type() ) )
            return tl::unexpected( sheetError( "Invalid, duplicate, or unsupported replacement: " + id ) );

        if( auto* symbol = dynamic_cast<SCH_SYMBOL*>( incoming->second );
            symbol && !symbol->GetLibSymbolRef() )
            return tl::unexpected( sheetError( "Symbol has no embedded library definition: " + id ) );

        replacements.emplace_back( old == existing.end() ? nullptr : old->second,
                std::unique_ptr<SCH_ITEM>( static_cast<SCH_ITEM*>( incoming->second->Clone() ) ) );
    }

    // Replacing a symbol also replaces its field/pin objects. Release selection
    // references (including the point editor's handles) before swapping them.
    if( selection && !seen.empty() )
        selection->ClearSelection();

    SCH_COMMIT commit( frame );

    for( SCH_ITEM* item : removals )
        commit.Remove( item, screen );

    for( auto& [old, item] : replacements )
    {
        item->SetParent( screen );

        if( old )
        {
            commit.Modify( old, screen ); // Capture the BEFORE image for Ctrl+Z.
            old->SwapItemData( item.get() );
        }
        else
        {
            commit.Add( item.release(), screen );
        }
    }

    commit.Push( request.description().empty() ? _( "Edit schematic via API" )
                                              : wxString::FromUTF8( request.description() ) );

    kiapi::schematic::types::ApplySheetItemsResponse response;
    response.set_changed_items( seen.size() );
    return response;
}


API_HANDLER_SCH::API_HANDLER_SCH( SCH_EDIT_FRAME* aFrame ) :
        API_HANDLER_EDITOR( aFrame )
{
    registerHandler<RunAction, RunActionResponse>( &API_HANDLER_SCH::handleRunAction );
    registerHandler<GetOpenDocuments, GetOpenDocumentsResponse>(
            &API_HANDLER_SCH::handleGetOpenDocuments );
    registerHandler<kiapi::schematic::types::GetSheetSnapshot,
                    kiapi::schematic::types::SheetSnapshot>(
            &API_HANDLER_SCH::handleGetSheetSnapshot );
    registerHandler<kiapi::schematic::types::ApplySheetItems,
                    kiapi::schematic::types::ApplySheetItemsResponse>(
            &API_HANDLER_SCH::handleApplySheetItems );
}


std::unique_ptr<COMMIT> API_HANDLER_SCH::createCommit()
{
    return std::make_unique<SCH_COMMIT>( static_cast<SCH_EDIT_FRAME*>( m_frame ) );
}


HANDLER_RESULT<RunActionResponse> API_HANDLER_SCH::handleRunAction(
        const HANDLER_CONTEXT<RunAction>& aCtx )
{
    if( auto busy = checkForBusy() )
        return tl::unexpected( *busy );

    if( !m_commits.empty() )
        return tl::unexpected( sheetError( "Finish outstanding API commits before running actions" ) );

    RunActionResponse response;
    response.set_status( m_frame->GetToolManager()->RunAction( aCtx.Request.action(), true )
                                 ? RunActionStatus::RAS_OK : RunActionStatus::RAS_INVALID );
    return response;
}


bool API_HANDLER_SCH::validateDocumentInternal( const DocumentSpecifier& aDocument ) const
{
    if( aDocument.type() != DocumentType::DOCTYPE_SCHEMATIC )
        return false;

    // TODO(JE) need serdes for SCH_SHEET_PATH <> SheetPath
    return true;

    //wxString currentPath = m_frame->GetCurrentSheet().PathAsString();
    //return 0 == aDocument.sheet_path().compare( currentPath.ToStdString() );
}


HANDLER_RESULT<GetOpenDocumentsResponse> API_HANDLER_SCH::handleGetOpenDocuments(
        const HANDLER_CONTEXT<GetOpenDocuments>& aCtx )
{
    if( aCtx.Request.type() != DocumentType::DOCTYPE_SCHEMATIC )
    {
        ApiResponseStatus e;

        // No message needed for AS_UNHANDLED; this is an internal flag for the API server
        e.set_status( ApiStatusCode::AS_UNHANDLED );
        return tl::unexpected( e );
    }

    GetOpenDocumentsResponse response;
    common::types::DocumentSpecifier doc;

    wxFileName fn( m_frame->GetCurrentFileName() );

    doc.set_type( DocumentType::DOCTYPE_SCHEMATIC );
    doc.set_board_filename( fn.GetFullName() );

    response.mutable_documents()->Add( std::move( doc ) );
    return response;
}


HANDLER_RESULT<std::unique_ptr<EDA_ITEM>> API_HANDLER_SCH::createItemForType( KICAD_T aType,
        EDA_ITEM* aContainer )
{
    if( !aContainer )
    {
        ApiResponseStatus e;
        e.set_status( ApiStatusCode::AS_BAD_REQUEST );
        e.set_error_message( "Tried to create an item in a null container" );
        return tl::unexpected( e );
    }

    if( aType == SCH_PIN_T && !dynamic_cast<SCH_SYMBOL*>( aContainer ) )
    {
        ApiResponseStatus e;
        e.set_status( ApiStatusCode::AS_BAD_REQUEST );
        e.set_error_message( fmt::format( "Tried to create a pin in {}, which is not a symbol",
                                          aContainer->GetFriendlyName().ToStdString() ) );
        return tl::unexpected( e );
    }
    else if( aType == SCH_SYMBOL_T && !dynamic_cast<SCHEMATIC*>( aContainer ) )
    {
        ApiResponseStatus e;
        e.set_status( ApiStatusCode::AS_BAD_REQUEST );
        e.set_error_message( fmt::format( "Tried to create a symbol in {}, which is not a "
                                          "schematic",
                                          aContainer->GetFriendlyName().ToStdString() ) );
        return tl::unexpected( e );
    }

    std::unique_ptr<EDA_ITEM> created = CreateItemForType( aType, aContainer );

    if( !created )
    {
        ApiResponseStatus e;
        e.set_status( ApiStatusCode::AS_BAD_REQUEST );
        e.set_error_message( fmt::format( "Tried to create an item of type {}, which is unhandled",
                                          magic_enum::enum_name( aType ) ) );
        return tl::unexpected( e );
    }

    return created;
}


HANDLER_RESULT<ItemRequestStatus> API_HANDLER_SCH::handleCreateUpdateItemsInternal( bool aCreate,
        const std::string& aClientName,
        const types::ItemHeader &aHeader,
        const google::protobuf::RepeatedPtrField<google::protobuf::Any>& aItems,
        std::function<void( ItemStatus, google::protobuf::Any )> aItemHandler )
{
    ApiResponseStatus e;

    auto containerResult = validateItemHeaderDocument( aHeader );

    if( !containerResult && containerResult.error().status() == ApiStatusCode::AS_UNHANDLED )
    {
        // No message needed for AS_UNHANDLED; this is an internal flag for the API server
        e.set_status( ApiStatusCode::AS_UNHANDLED );
        return tl::unexpected( e );
    }
    else if( !containerResult )
    {
        e.CopyFrom( containerResult.error() );
        return tl::unexpected( e );
    }

    SCH_SCREEN* screen = static_cast<SCH_EDIT_FRAME*>( m_frame )->GetScreen();
    EE_RTREE& screenItems = screen->Items();

    std::map<KIID, EDA_ITEM*> itemUuidMap;

    std::for_each( screenItems.begin(), screenItems.end(),
                   [&]( EDA_ITEM* aItem )
                   {
                       itemUuidMap[aItem->m_Uuid] = aItem;
                   } );

    EDA_ITEM* container = nullptr;

    if( containerResult->has_value() )
    {
        const KIID& containerId = **containerResult;

        if( itemUuidMap.count( containerId ) )
        {
            container = itemUuidMap.at( containerId );

            if( !container )
            {
                e.set_status( ApiStatusCode::AS_BAD_REQUEST );
                e.set_error_message( fmt::format(
                        "The requested container {} is not a valid schematic item container",
                        containerId.AsStdString() ) );
                return tl::unexpected( e );
            }
        }
        else
        {
            e.set_status( ApiStatusCode::AS_BAD_REQUEST );
            e.set_error_message( fmt::format(
                    "The requested container {} does not exist in this document",
                    containerId.AsStdString() ) );
            return tl::unexpected( e );
        }
    }

    COMMIT* commit = getCurrentCommit( aClientName );

    for( const google::protobuf::Any& anyItem : aItems )
    {
        ItemStatus status;
        std::optional<KICAD_T> type = TypeNameFromAny( anyItem );

        if( !type )
        {
            status.set_code( ItemStatusCode::ISC_INVALID_TYPE );
            status.set_error_message( fmt::format( "Could not decode a valid type from {}",
                                                   anyItem.type_url() ) );
            aItemHandler( status, anyItem );
            continue;
        }

        HANDLER_RESULT<std::unique_ptr<EDA_ITEM>> creationResult =
                createItemForType( *type, container );

        if( !creationResult )
        {
            status.set_code( ItemStatusCode::ISC_INVALID_TYPE );
            status.set_error_message( creationResult.error().error_message() );
            aItemHandler( status, anyItem );
            continue;
        }

        std::unique_ptr<EDA_ITEM> item( std::move( *creationResult ) );

        if( !item->Deserialize( anyItem ) )
        {
            e.set_status( ApiStatusCode::AS_BAD_REQUEST );
            e.set_error_message( fmt::format( "could not unpack {} from request",
                                              item->GetClass().ToStdString() ) );
            return tl::unexpected( e );
        }

        if( aCreate && itemUuidMap.count( item->m_Uuid ) )
        {
            status.set_code( ItemStatusCode::ISC_EXISTING );
            status.set_error_message( fmt::format( "an item with UUID {} already exists",
                                                   item->m_Uuid.AsStdString() ) );
            aItemHandler( status, anyItem );
            continue;
        }
        else if( !aCreate && !itemUuidMap.count( item->m_Uuid ) )
        {
            status.set_code( ItemStatusCode::ISC_NONEXISTENT );
            status.set_error_message( fmt::format( "an item with UUID {} does not exist",
                                                   item->m_Uuid.AsStdString() ) );
            aItemHandler( status, anyItem );
            continue;
        }

        status.set_code( ItemStatusCode::ISC_OK );
        google::protobuf::Any newItem;

        if( aCreate )
        {
            item->Serialize( newItem );
            commit->Add( item.release(), screen );

            if( !m_activeClients.count( aClientName ) )
                pushCurrentCommit( aClientName, _( "Added items via API" ) );
        }
        else
        {
            EDA_ITEM* edaItem = itemUuidMap[item->m_Uuid];

            if( SCH_ITEM* schItem = dynamic_cast<SCH_ITEM*>( edaItem ) )
            {
                schItem->SwapItemData( static_cast<SCH_ITEM*>( item.get() ) );
                schItem->Serialize( newItem );
                commit->Modify( schItem, screen );
            }
            else
            {
                wxASSERT( false );
            }

            if( !m_activeClients.count( aClientName ) )
                pushCurrentCommit( aClientName, _( "Created items via API" ) );
        }

        aItemHandler( status, newItem );
    }


    return ItemRequestStatus::IRS_OK;
}


void API_HANDLER_SCH::deleteItemsInternal( std::map<KIID, ItemDeletionStatus>& aItemsToDelete,
                                           const std::string& aClientName )
{
    // TODO
}


std::optional<EDA_ITEM*> API_HANDLER_SCH::getItemFromDocument( const DocumentSpecifier& aDocument,
                                                               const KIID& aId )
{
    if( !validateDocument( aDocument ) )
        return std::nullopt;

    // TODO

    return std::nullopt;
}
