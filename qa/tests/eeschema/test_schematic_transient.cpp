/*
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <boost/test/unit_test.hpp>
#include <properties/property_mgr.h>
#include <sch_field.h>
#include <sch_sheet.h>
#include <sch_screen.h>
#include <schematic.h>
#include <richio.h>
#include <sch_io/kicad_sexpr/sch_io_kicad_sexpr_parser.h>

BOOST_AUTO_TEST_CASE( TransientSchematicPreservesLiveEditorState )
{
    int notifications = 0;
    SCHEMATIC live( nullptr );
    SCH_FIELD field( nullptr );
    PROPERTY_MANAGER& properties = PROPERTY_MANAGER::Instance();
    properties.RegisterListener( TYPE_HASH( SCH_FIELD ),
            [&]( INSPECTABLE*, PROPERTY_BASE*, COMMIT* ) { ++notifications; } );

    {
        SCHEMATIC parsed( nullptr, true );
        BOOST_CHECK( SCHEMATIC::m_IsSchematicExists );
        BOOST_CHECK( parsed.GetTopLevelSheet( 0 )->GetScreen() );
    }

    BOOST_CHECK( SCHEMATIC::m_IsSchematicExists );
    properties.PropertyChanged( &field, nullptr );
    BOOST_CHECK_EQUAL( notifications, 1 );
}

BOOST_AUTO_TEST_CASE( MalformedTransientSchematicPreservesLiveEditorState )
{
    SCHEMATIC live( nullptr );
    const KIID original = live.GetTopLevelSheet( 0 )->GetScreen()->GetUuid();

    {
        SCHEMATIC parsed( nullptr, true );
        STRING_LINE_READER reader( "(not_a_schematic)", wxS( "IPC test" ) );
        SCH_IO_KICAD_SEXPR_PARSER parser( &reader );
        BOOST_CHECK_THROW( parser.ParseSchematic( parsed.GetTopLevelSheet( 0 ) ), IO_ERROR );
    }

    BOOST_CHECK( SCHEMATIC::m_IsSchematicExists );
    BOOST_CHECK( live.GetTopLevelSheet( 0 )->GetScreen()->GetUuid() == original );
}
