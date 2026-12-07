/*
	This file is part of VVV (Virtual Volumes View)

	Copyright (C) 2026, the eVVVolved project

	VVV is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	VVV is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with VVV; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/

// Lean unit tests for the pure helpers (no GUI, no database): run with
//   ctest --test-dir <build dir> -C Release
// Add cases here instead of pulling a test framework in for a handful of
// functions; introduce Catch2/GoogleTest only if this outgrows plain checks.

#include "utils.h"
#include "window_position.h"

#include <wx/longlong.h>
#include <wx/string.h>

#include <iostream>

static int g_Failures = 0;

static void Check( bool condition, const wxString& what )
{
	if( !condition ) {
		std::cerr << "FAIL: " << what.utf8_str() << "\n";
		g_Failures++;
	}
}

static void CheckEqual( const wxString& actual, const wxString& expected, const wxString& what )
{
	if( actual != expected ) {
		std::cerr << "FAIL: " << what.utf8_str() << ": got \"" << actual.utf8_str()
		          << "\", expected \"" << expected.utf8_str() << "\"\n";
		g_Failures++;
	}
}

int main()
{
	// binary size units, including the rounding that crosses into the next unit
	CheckEqual( CUtils::HumanReadableFileSize( 0 ), wxT("0 B"), wxT("size 0") );
	CheckEqual( CUtils::HumanReadableFileSize( 512 ), wxT("512 B"), wxT("size 512") );
	CheckEqual( CUtils::HumanReadableFileSize( 1024 ), wxT("1.0 KiB"), wxT("size 1 KiB") );
	CheckEqual( CUtils::HumanReadableFileSize( 1536 ), wxT("1.5 KiB"), wxT("size 1.5 KiB") );
	CheckEqual( CUtils::HumanReadableFileSize( 1024 * 1024 ), wxT("1.0 MiB"), wxT("size 1 MiB") );
	CheckEqual( CUtils::HumanReadableFileSize( 1024LL * 1024 * 1024 ), wxT("1.0 GiB"), wxT("size 1 GiB") );
	CheckEqual( CUtils::HumanReadableFileSize( 1024 * 1024 - 1 ), wxT("1.0 MiB"), wxT("size rounds up to MiB") );

	// track lengths: hours only when needed, no wxDateTime (which wraps at 24 h)
	CheckEqual( CUtils::ConvertSecondsToTimeString( 0 ), wxT("00:00"), wxT("time 0") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 59 ), wxT("00:59"), wxT("time 59 s") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 60 ), wxT("01:00"), wxT("time 60 s") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 3600 ), wxT("01:00:00"), wxT("time 1 h") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 86399 ), wxT("23:59:59"), wxT("time 23:59:59") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 86400 ), wxT("24:00:00"), wxT("time 24 h") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 90061 ), wxT("25:01:01"), wxT("time 25 h") );

	// SQL literal quoting
	CheckEqual( CUtils::ExpandSingleQuotes( wxT("O'Brien") ), wxT("O''Brien"), wxT("quote expansion") );
	CheckEqual( CUtils::ExpandSingleQuotes( wxT("plain") ), wxT("plain"), wxT("quote expansion, no quote") );

	// saved window positions: reject absurd values, accept ordinary ones
	Check( CWindowPosition::CheckCoordinates( 100, 100, 400, 300 ), wxT("ordinary position accepted") );
	Check( !CWindowPosition::CheckCoordinates( -5000, -5000, 400, 300 ), wxT("off-screen position rejected") );
	Check( !CWindowPosition::CheckCoordinates( 100, 100, 50, 50 ), wxT("tiny window rejected") );

	if( g_Failures == 0 )
		std::cout << "All helper tests passed.\n";
	return g_Failures == 0 ? 0 : 1;
}
