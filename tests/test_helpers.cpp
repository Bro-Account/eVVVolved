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
#include "decode_search_string.h"
#include "window_position.h"

#include <wx/longlong.h>
#include <wx/string.h>
#include <wx/fileconf.h>
#include <wx/filename.h>

#include <iostream>
#include <vector>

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

	// more size unit boundaries
	CheckEqual( CUtils::HumanReadableFileSize( 999 ), wxT("999 B"), wxT("size 999 B") );
	CheckEqual( CUtils::HumanReadableFileSize( 1024LL * 1024 * 1024 * 1024 ), wxT("1.0 TiB"), wxT("size 1 TiB") );

	// more track lengths, just below and above an hour
	CheckEqual( CUtils::ConvertSecondsToTimeString( 3599 ), wxT("59:59"), wxT("time 59:59") );
	CheckEqual( CUtils::ConvertSecondsToTimeString( 3601 ), wxT("01:00:01"), wxT("time 1 h 1 s") );

	// integer formatting
	CheckEqual( CUtils::long2string( 0 ), wxT("0"), wxT("long 0") );
	CheckEqual( CUtils::long2string( -7 ), wxT("-7"), wxT("long -7") );
	CheckEqual( CUtils::long2string( 1234567890 ), wxT("1234567890"), wxT("long 1234567890") );

	// every quote is doubled
	CheckEqual( CUtils::ExpandSingleQuotes( wxT("a'b'c") ), wxT("a''b''c"), wxT("quote expansion, two quotes") );

	// UTF-8 database conversions round-trip non-ASCII text
	{
		const wxString samples[] = { wxT("plain"), wxT("Gr\u00F6\u00DFe"), wxT("\u65E5\u672C\u8A9E"), wxT("na\u00EFve - ok") };
		for( size_t i = 0; i < sizeof( samples ) / sizeof( samples[0] ); i++ ) {
			CheckEqual( CUtils::DBstd2wx( CUtils::DBwx2std( samples[i] ) ), samples[i], wxT("db utf8 roundtrip ") + samples[i] );
		}
	}

	// thousands separators: the separator depends on the locale, the grouping
	// does not - 7 digits become 5 digits + 2 separators
	{
		const wxString grouped = CUtils::AddThousandsSeparators( wxT("1234567") );
		wxString digits;
		for( size_t i = 0; i < grouped.Len(); i++ )
			if( grouped[i] >= wxT('0') && grouped[i] <= wxT('9') ) digits += grouped[i];
		CheckEqual( digits, wxT("1234567"), wxT("thousands separators keep digits") );
		Check( grouped.Len() == 9, wxT("thousands separators group 7 digits") );
	}

	// dark-mode artwork: gray pixels take the target color (alpha kept),
	// colored artwork is left alone
	{
		wxImage icon( 2, 1 );
		icon.SetRGB( 0, 0, 64, 64, 64 );
		icon.SetRGB( 1, 0, 14, 108, 188 );
		icon.InitAlpha();
		icon.SetAlpha( 0, 0, 128 );
		CUtils::RecolorMonochromePixels( icon, wxColour( 230, 230, 230 ) );
		Check( icon.GetRed(0,0) == 230 && icon.GetGreen(0,0) == 230 && icon.GetBlue(0,0) == 230, wxT("gray icon pixel recolored") );
		Check( icon.GetAlpha(0,0) == 128, wxT("icon alpha kept") );
		Check( icon.GetRed(1,0) == 14 && icon.GetGreen(1,0) == 108 && icon.GetBlue(1,0) == 188, wxT("colored icon pixel kept") );
	}

	// search string decoding: the WHERE clauses handed to the file queries
	{
		CDecodeSearchString ds( wxT("foo") );
		Check( ds.DecodeString(), wxT("search decodes one word") );
		CheckEqual( ds.CreateWhereClause( wxT("FILE_NAME"), fskContains ),
			wxT("((UPPER(FILE_NAME) LIKE '%foo%' ESCAPE '/'))"), wxT("search contains") );

		CDecodeSearchString twoWords( wxT("foo bar") );
		twoWords.DecodeString();
		CheckEqual( twoWords.CreateWhereClause( wxT("FILE_NAME"), fskIsEqual ),
			wxT("((UPPER(FILE_NAME) = 'foo') OR (UPPER(FILE_NAME) = 'bar'))"),
			wxT("search equal, two words are ORed") );

		CDecodeSearchString required( wxT("+need -skip other") );
		required.DecodeString();
		CheckEqual( required.CreateWhereClause( wxT("FILE_NAME"), fskStartsWith ),
			wxT("((UPPER(FILE_NAME) LIKE 'other%' ESCAPE '/')) AND ((UPPER(FILE_NAME) LIKE 'need%' ESCAPE '/')) AND ((NOT UPPER(FILE_NAME) LIKE 'skip%' ESCAPE '/'))"),
			wxT("search required/excluded") );

		// quoted text stays one token
		CDecodeSearchString sentence( wxT("\"one two\"") );
		sentence.DecodeString();
		CheckEqual( sentence.CreateWhereClause( wxT("FILE_NAME"), fskContains ),
			wxT("((UPPER(FILE_NAME) LIKE '%one two%' ESCAPE '/'))"), wxT("search quoted sentence") );

		// LIKE wildcards and the escape character are escaped
		CDecodeSearchString underscore( wxT("a_b") );
		underscore.DecodeString();
		CheckEqual( underscore.CreateWhereClause( wxT("FILE_NAME"), fskContains ),
			wxT("((UPPER(FILE_NAME) LIKE '%a/_b%' ESCAPE '/'))"), wxT("search escapes underscore") );

		CDecodeSearchString quote( wxT("it's") );
		quote.DecodeString();
		CheckEqual( quote.CreateWhereClause( wxT("FILE_NAME"), fskContains ),
			wxT("((UPPER(FILE_NAME) LIKE '%it''s%' ESCAPE '/'))"), wxT("search doubles the quote") );

		// an unterminated quote is an error
		CDecodeSearchString broken( wxT("\"abc") );
		Check( !broken.DecodeString(), wxT("search rejects unterminated quote") );

		// an empty search gives no where clause
		CDecodeSearchString empty( wxT("") );
		Check( empty.DecodeString(), wxT("search decodes empty string") );
		CheckEqual( empty.CreateWhereClause( wxT("FILE_NAME"), fskContains ), wxT(""), wxT("search empty clause") );
	}

	// a restored window must overlap a display: the multi-monitor positions
	// and the visibility thresholds, checked without a real display
	{
		const std::vector<wxRect> oneDisplay = { wxRect( 0, 0, 1920, 1080 ) };
		Check( CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 100, 100, 800, 600 ), oneDisplay ), wxT("window inside the display") );
		Check( !CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 1920, 0, 800, 600 ), oneDisplay ), wxT("window beside the display") );
		Check( CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 1800, 100, 800, 600 ), oneDisplay ), wxT("120px overlap is visible") );
		Check( !CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 1850, 100, 800, 600 ), oneDisplay ), wxT("70px overlap is not visible") );
		Check( !CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 0, 1060, 800, 600 ), oneDisplay ), wxT("20px height overlap is not visible") );
		const std::vector<wxRect> twoDisplays = { wxRect( 0, 0, 1920, 1080 ), wxRect( -1280, 0, 1280, 1024 ) };
		Check( CWindowPosition::IsVisibleOnAnyDisplay( wxRect( -1000, 100, 800, 600 ), twoDisplays ), wxT("window on the left monitor") );
		Check( CWindowPosition::IsVisibleOnAnyDisplay( wxRect( 0, 0, 800, 600 ), std::vector<wxRect>() ), wxT("no display information keeps the window") );
	}

	// CheckCoordinates() asks the display about its geometry, so only the
	// size checks are tested here: this test also runs headless in CI where
	// there is no GDK screen. The GUI smoke test covers the rest.
	Check( !CWindowPosition::CheckCoordinates( 100, 100, 50, 50 ), wxT("tiny window rejected") );
	Check( !CWindowPosition::CheckCoordinates( 100, 100, 99, 500 ), wxT("narrow window rejected") );
	Check( !CWindowPosition::CheckCoordinates( 100, 100, 500, 99 ), wxT("short window rejected") );

	// folder icon color: the Explorer amber default, a configured value and
	// a malformed one, using a temporary config file
	{
		wxConfigBase* saved = wxConfigBase::Get( false );
		const wxString cfgFile = wxFileName::CreateTempFileName( wxT("vvvtest") );
		{
			wxFileConfig conf( wxEmptyString, wxEmptyString, cfgFile, wxEmptyString, wxCONFIG_USE_LOCAL_FILE );
			wxConfigBase::Set( &conf );
			Check( CUtils::FolderIconColorFromConfig() == wxColour( FOLDER_COLOR_DEFAULT ), wxT("folder color default") );
			conf.SetPath( wxT("/Settings") );
			conf.Write( wxT("FolderColor"), wxT("#123456") );
			const wxColour fromConfig = CUtils::FolderIconColorFromConfig();
			Check( fromConfig.Red() == 0x12 && fromConfig.Green() == 0x34 && fromConfig.Blue() == 0x56, wxT("folder color from config") );
			conf.Write( wxT("FolderColor"), wxT("not a colour") );
			Check( CUtils::FolderIconColorFromConfig() == wxColour( FOLDER_COLOR_DEFAULT ), wxT("malformed folder color falls back") );
		}
		wxConfigBase::Set( saved );
		wxRemoveFile( cfgFile );
	}

	if( g_Failures == 0 )
		std::cout << "All helper tests passed.\n";
	return g_Failures == 0 ? 0 : 1;
}
