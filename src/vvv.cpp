/*
	This file is part of VVV (Virtual Volumes View)

	Copyright (C) 2007, the VVV Development team

	Author: Fulvio Senore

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

/////////////////////////////////////////////////////////////////////////////
// Name:        vvv.cpp
// Purpose:     
// Author:      
// Modified by: 
// Created:     29/12/2006 11:55:13
// RCS-ID:      
// Copyright:   
// Licence:     
/////////////////////////////////////////////////////////////////////////////

#if defined(__GNUG__) && !defined(NO_GCC_PRAGMA)
#pragma implementation "vvv.h"
#endif

// For compilers that support precompilation, includes "wx/wx.h".
#include "wx/wxprec.h"

#ifdef __BORLANDC__
#pragma hdrstop
#endif

#if !wxUSE_EXCEPTIONS
    #error "This application requires wxUSE_EXCEPTIONS == 1"
#endif // !wxUSE_EXCEPTIONS

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

////@begin includes
////@end includes

#include "wx/log.h"
#include "wx/cmdline.h"
#include "wx/msgout.h"
#include "wx/tokenzr.h"
#include "wx/wfstream.h"
#include "wx/txtstrm.h"
#include "wx/apptrait.h"
#include "wx/filename.h"
#include "wx/filefn.h"
#include "wx/dir.h"
#include "wx/sysopt.h"
#include "wx/stdpaths.h"
#include "wx/config.h"
#include "wx/fileconf.h"

#include <vector>
#include <utility>
#include <map>
#include <string>
#include <iostream>

#include "vvv.h"
#include "catalog_volume_functions.h"
#include "data_interface/base_db.h"
#include "data_interface/data_error.h"
#include "data_interface/paths.h"
#include "data_interface/files.h"
#include "data_interface/virtual_paths.h"
#include "data_interface/virtual_files.h"
#include "data_interface/firebird_db.h"
#include "decode_search_string.h"
#include "chooselang.h"
#include "shell_editor.h"

#ifdef __WXMSW__
#include "wx/msw/wrapwin.h"
#include "windows_specific.h"
#include <stdio.h>
#include <io.h>
#else
#include <unistd.h>
#endif

////@begin XPM images
////@end XPM images

#if defined(__WXMSW__) && defined(VVV_CONSOLE_ENTRY)
// The command line output is written as UTF-8 bytes. wxWidgets and wxLocale
// call setlocale during startup, which resets the console code page, so it
// must be switched to UTF-8 again after those calls (wmain in vvvc.cpp saves
// the original pages and restores them when the program ends).
static void EnableConsoleUtf8() {
	if( GetConsoleOutputCP() != 0 )
		SetConsoleOutputCP( CP_UTF8 );
	if( GetConsoleCP() != 0 )
		SetConsoleCP( CP_UTF8 );
}
#endif

/*!
 * Application instance implementation
 */

////@begin implement app
#if ( defined(__WXMSW__) && defined(VVV_CONSOLE_ENTRY) ) || defined(__WXGTK__)
// vvvc.cpp supplies main() on Windows; on wxGTK the main() at the bottom of
// this file decodes the UTF-8 command line and calls wxEntry()
DECLARE_APP( CVvvApp )
IMPLEMENT_APP_NO_MAIN( CVvvApp )
#else
IMPLEMENT_APP( CVvvApp )
#endif
////@end implement app

/*!
 * CVvvApp type definition
 */

IMPLEMENT_CLASS( CVvvApp, wxApp )

/*!
 * CVvvApp event table definition
 */

BEGIN_EVENT_TABLE( CVvvApp, wxApp )

////@begin CVvvApp event table entries
////@end CVvvApp event table entries

END_EVENT_TABLE()


static const wxCmdLineEntryDesc g_cmdLineDesc[] = 
{
	{ wxCMD_LINE_SWITCH, "h", "help", "shows this help message", wxCMD_LINE_VAL_NONE, wxCMD_LINE_OPTION_HELP },
	{ wxCMD_LINE_SWITCH, NULL, "version", "shows the program version", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_OPTION, "s", "settings", "uses this INI file to store the settings instead of the default location", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, "d", "data-folder", "default folder for the file dialogs", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_SWITCH, NULL, "no-audio", "does not catalog audio metadata (catalog and update commands)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_OPTION, NULL, "volume-name", "volume name for the catalog command (default: the volume label)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_SWITCH, "r", "recursive", "lists the content of subfolders too (list command)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, NULL, "folders", "lists folders too, with a trailing separator (list command)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, NULL, "no-files", "lists only folders (list command)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, NULL, "plain", "name-only listing, without size and date (list command, shell ls)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_OPTION, NULL, "volume", "volume to search in (search command)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "path", "folder to search in, inside the volume (search command)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "mode", "search mode: equal, starts-with or contains (search command, default: contains)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "virtual", "virtual folder path to export, separated by / (export command)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "output", "writes to this file instead of the standard output (export command)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "separator", "field separator: \",\", \"tab\" or \"|\" (export command, default: \",\")", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_SWITCH, NULL, "no-headers", "does not write the column headers (export command)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_OPTION, NULL, "format", "output format: text, json or csv (list, search and info commands)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_OPTION, NULL, "log", "appends a log of the command (start, end, exit code) to this file", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_SWITCH, "q", "quiet", "does not print the success messages (errors are always printed)", wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_PARAM, NULL, NULL, "command and its parameters, or a catalog to open", wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL | wxCMD_LINE_PARAM_MULTIPLE },
	{ wxCMD_LINE_NONE }
};

// The raw command line scan below runs before the wxCmdLineParser exists: the
// wxGTK entry point uses it to decide whether GTK must be initialized at all,
// and the early exit logging uses it to find --log before parsing can fail.
struct RawCliScan {
	std::vector<wxString> positionals;
	wxString logFile;
	bool hasCommandOnlyOption = false;
	bool hasHelp = false;
	bool hasVersion = false;
	bool error = false;
};

static const wxCmdLineEntryDesc* FindCliOptionLong( const wxString& name ) {
	for( const wxCmdLineEntryDesc* d = g_cmdLineDesc; d->kind != wxCMD_LINE_NONE; ++d ) {
		if( d->kind != wxCMD_LINE_OPTION && d->kind != wxCMD_LINE_SWITCH )
			continue;
		if( d->longName != NULL && name == wxString( d->longName ) )
			return d;
	}
	return NULL;
}

static const wxCmdLineEntryDesc* FindCliOptionShort( wxChar name ) {
	for( const wxCmdLineEntryDesc* d = g_cmdLineDesc; d->kind != wxCMD_LINE_NONE; ++d ) {
		if( d->kind != wxCMD_LINE_OPTION && d->kind != wxCMD_LINE_SWITCH )
			continue;
		if( d->shortName != NULL && d->shortName[0] == (char) name )
			return d;
	}
	return NULL;
}

static bool IsCommandOnlyCliOption( const wxCmdLineEntryDesc* d ) {
	if( d == NULL || d->longName == NULL )
		return false;
	const wxString name( d->longName );
	// --log and --quiet are documented as global options: they may accompany
	// the GUI catalog argument, so they do not make an invocation a command
	return name == wxT("no-audio") || name == wxT("volume-name")
		|| name == wxT("recursive") || name == wxT("folders")
		|| name == wxT("no-files") || name == wxT("plain")
		|| name == wxT("volume") || name == wxT("path") || name == wxT("mode")
		|| name == wxT("virtual") || name == wxT("output")
		|| name == wxT("separator") || name == wxT("no-headers")
		|| name == wxT("format");
}

static RawCliScan ScanRawCliArgs( int argc, wxChar **argv ) {
	RawCliScan scan;
	bool endOfOptions = false;
	for( int i = 1; i < argc; i++ ) {
		const wxString arg = argv[i] != NULL ? wxString( argv[i] ) : wxString();
		if( !endOfOptions && arg == wxT("--") ) {
			endOfOptions = true;
			continue;
		}
		if( !endOfOptions && arg.StartsWith( wxT("--") ) && arg.length() > 2 ) {
			wxString rest = arg.Mid( 2 );
			wxString name = rest;
			wxString attached;
			bool hasAttached = false;
			int sep = rest.Find( '=' );
			const int colon = rest.Find( ':' );
			if( sep < 0 || ( colon >= 0 && colon < sep ) )
				sep = colon;
			if( sep >= 0 ) {
				name = rest.Left( sep );
				attached = rest.Mid( sep + 1 );
				hasAttached = true;
			}
			const wxCmdLineEntryDesc* d = FindCliOptionLong( name );
			if( d == NULL ) {
				scan.error = true;
				continue;
			}
			if( d->kind == wxCMD_LINE_OPTION ) {
				if( !hasAttached ) {
					if( i + 1 < argc )
						attached = argv[++i] != NULL ? wxString( argv[i] ) : wxString();
					else
						scan.error = true;
				}
				if( name == wxT("log") )
					scan.logFile = attached;
			}
			else {
				if( hasAttached )
					scan.error = true;
				if( name == wxT("help") )
					scan.hasHelp = true;
				else if( name == wxT("version") )
					scan.hasVersion = true;
			}
			if( IsCommandOnlyCliOption( d ) )
				scan.hasCommandOnlyOption = true;
			continue;
		}
		if( !endOfOptions && arg.StartsWith( wxT("-") ) && arg.length() > 1 ) {
			const wxChar shortName = arg[1];
			const wxCmdLineEntryDesc* d = FindCliOptionShort( shortName );
			if( d == NULL ) {
				scan.error = true;
				continue;
			}
			wxString remainder = arg.Mid( 2 );
			if( d->kind == wxCMD_LINE_OPTION ) {
				if( remainder.empty() ) {
					if( i + 1 < argc )
						remainder = argv[++i] != NULL ? wxString( argv[i] ) : wxString();
					else
						scan.error = true;
				}
				else if( remainder[0] == ':' || remainder[0] == '=' )
					remainder = remainder.Mid( 1 );
			}
			else {
				if( !remainder.empty() )
					scan.error = true;
				if( shortName == 'h' )
					scan.hasHelp = true;
			}
			if( IsCommandOnlyCliOption( d ) )
				scan.hasCommandOnlyOption = true;
			continue;
		}
		scan.positionals.push_back( arg );
	}
	return scan;
}



bool CVvvApp::IsCliInvocation( int argc, wxChar **argv ) {
	const RawCliScan scan = ScanRawCliArgs( argc, argv );
	if( scan.error || scan.hasHelp || scan.hasVersion )
		return true;
	if( !scan.positionals.empty() ) {
		if( CommandFromName( scan.positionals[0] ) != cliNoCommand )
			return true;
		if( scan.positionals.size() > 1 )
			return true;	// unknown command with arguments: report it as a CLI error
	}
	return scan.hasCommandOnlyOption;
}

bool CVvvApp::Initialize( int& argc, wxChar **argv ) {
#ifdef __WXGTK__
	// Command line invocations must not need an X11/Wayland display, and
	// file names/arguments are UTF-8 bytes even when the process locale is C.
	if( IsCliInvocation( argc, argv ) ) {
		m_headlessCli = true;
		wxSetEnv( wxT("G_FILENAME_ENCODING"), wxT("UTF-8") );
		const bool result = wxAppConsole::Initialize( argc, argv );
		wxConvCurrent = &wxConvUTF8;
		wxConvFileName = &wxConvUTF8;
		return result;
	}
#endif
	return wxApp::Initialize( argc, argv );
}

void CVvvApp::CleanUp() {
#ifdef __WXGTK__
	if( m_headlessCli ) {
		wxAppConsole::CleanUp();
		return;
	}
#endif
	wxApp::CleanUp();
}

wxAppTraits *CVvvApp::CreateTraits() {
#ifdef __WXGTK__
	if( m_headlessCli )
		return new wxConsoleAppTraits;
#endif
	return wxApp::CreateTraits();
}

// default name for a new volume: the volume label on Windows, the last part
// of the path elsewhere
static wxString DefaultVolumeName( const wxString& path ) {
#ifdef __WXMSW__
	wxString winPath = path;
	if( !winPath.EndsWith( wxT("\\") ) )
		winPath += wxT("\\");
	const wxString label = GetVolumeName( winPath );
	if( !label.empty() )
		return label;
#endif
	wxString clean = path;
	while( clean.length() > 1 && clean.EndsWith( wxFileName::GetPathSeparator() ) )
		clean.RemoveLast();
	wxString name = wxFileName( clean ).GetName();
	if( name.empty() )
		name = clean;
	return name;
}

// the directory the program was started from: on macOS OnInit switches the
// working directory to the app folder, so relative command line paths must be
// resolved against the startup directory instead
static wxString g_startupDir;

static wxString CliWorkingDirectory() {
	if( !g_startupDir.empty() && wxGetCwd() != g_startupDir )
		return g_startupDir;
	return wxGetCwd();
}

// resolves a relative command line file path against the directory the
// program was started from; when the working directory has not changed the
// typed path is returned as it is
static wxString ResolveCliPath( const wxString& path ) {
	if( path.empty() || wxIsAbsolutePath( path ) || g_startupDir.empty() || wxGetCwd() == g_startupDir )
		return path;
	wxFileName fn( path );
	fn.MakeAbsolute( g_startupDir );
	return fn.GetFullPath();
}

// makes a volume path absolute relative to the current directory and resolves
// "." and "..": the path is stored in the catalog, so it must not depend on
// the working directory of the command that cataloged or updated the volume
static wxString NormalizeVolumePath( const wxString& path ) {
	wxFileName fn = wxFileName::DirName( path );
	if( !fn.MakeAbsolute( CliWorkingDirectory() ) )
		return path;
	wxString full = fn.GetFullPath();
	const wxString sep = wxFileName::GetPathSeparator();
	// like the paths chosen in the graphical interface, no trailing separator
	// except on a drive root ("D:\")
	while( full.length() > 1 && full.EndsWith( sep ) ) {
		const wxString trimmed = full.Left( full.length() - 1 );
		if( trimmed.EndsWith( wxT(":") ) )
			break;
		full = trimmed;
	}
	return full;
}

// the name to show in the per-command usage lines: the console binary on
// Windows, the single executable elsewhere
static wxString CliProgramName() {
#ifdef __WXMSW__
	return wxT("vvvc");
#else
	return wxT("vvv");
#endif
}

// joins a folder and a name, without doubling the separator at a root
static wxString JoinPath( const wxString& folder, const wxString& name ) {
	if( folder.empty() )
		return name;
	if( folder.EndsWith( wxFileName::GetPathSeparator() ) )
		return folder + name;
	return folder + wxFileName::GetPathSeparator() + name;
}

// pads a string with spaces on the left, up to the given width
static wxString PadLeft( const wxString& text, size_t width ) {
	if( text.length() >= width )
		return text;
	return wxString( wxT(' '), width - text.length() ) + text;
}

// pads a string with spaces on the right, up to the given width
static wxString PadRight( const wxString& text, size_t width ) {
	if( text.length() >= width )
		return text;
	return text + wxString( wxT(' '), width - text.length() );
}

// reads the direct subfolders of a folder
static void ReadSubfolders( int64_t volumeID, int64_t folderID, std::vector<std::pair<int64_t, wxString> >& subfolders ) {
	CPaths paths;
	paths.DBStartQueryListPaths( volumeID, CNullableLong( folderID ) );
	while( !paths.IsEOF() ) {
		subfolders.push_back( std::make_pair( (int64_t) paths.PathID, paths.PathName ) );
		paths.DBNextRow();
	}
}

// quotes a CSV field like the GUI export: always quoted, inner quotes doubled
static wxString FormatStringForCSV( wxString s ) {
	s.Replace( wxT("\""), wxT("\"\"") );
	return wxT("\"") + s + wxT("\"");
}

// escapes a string for a JSON value (quotes and control characters)
static wxString JsonEscape( const wxString& s ) {
	wxString out;
	for( size_t i = 0; i < s.length(); i++ ) {
		const wxUniChar c = s[i];
		switch( c.GetValue() ) {
			case '"': out += wxT("\\\""); break;
			case '\\': out += wxT("\\\\"); break;
			case '\n': out += wxT("\\n"); break;
			case '\r': out += wxT("\\r"); break;
			case '\t': out += wxT("\\t"); break;
			default:
				if( c.GetValue() < 0x20 )
					out += wxString::Format( wxT("\\u%04x"), (unsigned int) c.GetValue() );
				else
					out += c;
				break;
		}
	}
	return out;
}

// one value of a row: text (quoted), a number (unquoted in JSON and CSV) or
// null (JSON null, empty CSV field)
struct CCliValue {
	enum Kind { text, number, nullValue };
	Kind kind;
	wxString value;
	CCliValue() : kind( nullValue ) {}
	static CCliValue Text( const wxString& v ) {
		CCliValue c;
		c.kind = text;
		c.value = v;
		return c;
	}
	static CCliValue Number( const wxString& v ) {
		CCliValue c;
		c.kind = number;
		c.value = v;
		return c;
	}
	static CCliValue Null() { return CCliValue(); }
};

// writes rows as they are produced: plain lines in text format (the first
// field only), quoted fields with a header in CSV, or a JSON array of
// objects. The field names are not translated: scripts read them.
class CCliRowWriter {
public:
	CCliRowWriter( const wxString& format, const std::vector<wxString>& keys )
		: m_format( format ), m_keys( keys ), m_first( true ) {
		if( m_format == wxT("csv") ) {
			wxString header;
			for( size_t i = 0; i < m_keys.size(); i++ ) {
				if( i > 0 ) header += wxT(",");
				header += FormatStringForCSV( m_keys[i] );
			}
			CUtils::MsgStdout( header );
		}
	}
	~CCliRowWriter() {
		if( m_format == wxT("json") )
			CUtils::MsgStdout( m_first ? wxString( wxT("[]") ) : wxString( wxT("]") ) );
	}
	void WriteRow( const std::vector<wxString>& values ) {
		std::vector<CCliValue> typed;
		typed.reserve( values.size() );
		for( size_t i = 0; i < values.size(); i++ )
			typed.push_back( CCliValue::Text( values[i] ) );
		WriteRow( typed );
	}
	void WriteRow( const std::vector<CCliValue>& values ) {
		if( m_format == wxT("json") ) {
			wxString row = wxT("{");
			for( size_t i = 0; i < values.size(); i++ ) {
				if( i > 0 ) row += wxT(", ");
				row += wxT("\"") + m_keys[i] + wxT("\": ");
				if( values[i].kind == CCliValue::text )
					row += wxT("\"") + JsonEscape( values[i].value ) + wxT("\"");
				else if( values[i].kind == CCliValue::number )
					row += values[i].value;
				else
					row += wxT("null");
			}
			row += wxT("}");
			if( m_first ) {
				CUtils::MsgStdout( wxT("[") );
				m_first = false;
			}
			else
				row = wxT(",") + row;
			CUtils::MsgStdout( row );
		}
		else if( m_format == wxT("csv") ) {
			wxString row;
			for( size_t i = 0; i < values.size(); i++ ) {
				if( i > 0 ) row += wxT(",");
				if( values[i].kind == CCliValue::text )
					row += FormatStringForCSV( values[i].value );
				else if( values[i].kind == CCliValue::number )
					row += values[i].value;
			}
			CUtils::MsgStdout( row );
		}
		else if( !values.empty() && values[0].kind == CCliValue::text )
			CUtils::MsgStdout( values[0].value );
	}
	void WriteRow( const wxString& value ) {
		std::vector<wxString> values;
		values.push_back( value );
		WriteRow( values );
	}

private:
	wxString m_format;
	std::vector<wxString> m_keys;
	bool m_first;
};

// writes the entries of a folder listing: detailed text columns (size,
// modification time, path), plain names only, or the machine formats rows
// (fields path, size, modified; size is null for folders)
class CCliListWriter {
public:
	CCliListWriter( const wxString& format, bool plain, bool fullPath )
		: m_plain( plain ), m_fullPath( fullPath ), m_rows( NULL ) {
		if( format == wxT("json") || format == wxT("csv") ) {
			std::vector<wxString> keys;
			keys.push_back( wxT("path") );
			keys.push_back( wxT("size") );
			keys.push_back( wxT("modified") );
			m_rows = new CCliRowWriter( format, keys );
		}
	}
	~CCliListWriter() { delete m_rows; }
	void WriteEntry( const wxString& fullPath, const wxString& shortName, bool isFolder, const wxLongLong& size, const wxDateTime& date ) {
		if( m_rows != NULL ) {
			std::vector<CCliValue> values;
			values.push_back( CCliValue::Text( fullPath ) );
			values.push_back( isFolder ? CCliValue::Null() : CCliValue::Number( size.ToString() ) );
			values.push_back( CCliValue::Text( date.IsValid() ? date.FormatISOCombined( ' ' ) : wxString( wxT("-") ) ) );
			m_rows->WriteRow( values );
			return;
		}
		const wxString displayPath = m_fullPath ? fullPath : shortName;
		if( m_plain ) {
			CUtils::MsgStdout( displayPath );
			return;
		}
		const wxString sizeText = isFolder ? wxString( wxT("<DIR>") ) : size.ToString();
		const wxString dateText = date.IsValid() ? date.FormatISOCombined( ' ' ) : wxString( wxT("-") );
		CUtils::MsgStdout( PadLeft( sizeText, 12 ) + wxT("  ") + PadRight( dateText, 19 ) + wxT("  ") + displayPath );
	}

private:
	bool m_plain;
	bool m_fullPath;
	CCliRowWriter* m_rows;
};

// prints name/value pairs as two CSV columns or as one JSON object; numeric
// values are written as numbers
static void PrintNameValueRows( const wxString& format, const std::vector<std::pair<wxString, CCliValue> >& rows ) {
	if( format == wxT("csv") ) {
		CUtils::MsgStdout( FormatStringForCSV( wxT("name") ) + wxT(",") + FormatStringForCSV( wxT("value") ) );
		for( size_t i = 0; i < rows.size(); i++ ) {
			wxString line = FormatStringForCSV( rows[i].first ) + wxT(",");
			if( rows[i].second.kind == CCliValue::text )
				line += FormatStringForCSV( rows[i].second.value );
			else if( rows[i].second.kind == CCliValue::number )
				line += rows[i].second.value;
			CUtils::MsgStdout( line );
		}
	}
	else if( format == wxT("json") ) {
		wxString obj = wxT("{");
		for( size_t i = 0; i < rows.size(); i++ ) {
			if( i > 0 ) obj += wxT(", ");
			obj += wxT("\"") + rows[i].first + wxT("\": ");
			if( rows[i].second.kind == CCliValue::text )
				obj += wxT("\"") + JsonEscape( rows[i].second.value ) + wxT("\"");
			else if( rows[i].second.kind == CCliValue::number )
				obj += rows[i].second.value;
			else
				obj += wxT("null");
		}
		obj += wxT("}");
		CUtils::MsgStdout( obj );
	}
}

// a file row of a folder listing
struct FileListEntry {
	wxString name;
	wxLongLong size;
	wxDateTime date;
};

// reads the direct subfolders, the modification time stored for each of them
// (the folder rows of the FILES table) and the files of a folder
static void ReadFolderEntries( int64_t volumeID, int64_t folderID, bool readFolders, bool readFiles,
	std::vector<std::pair<int64_t, wxString> >& subfolders, std::map<int64_t, wxDateTime>& folderDates,
	std::vector<FileListEntry>& fileEntries ) {
	if( readFolders )
		ReadSubfolders( volumeID, folderID, subfolders );
	if( !readFolders && !readFiles )
		return;
	CFiles files;
	files.DBStartQueryListFiles( folderID );
	while( !files.IsEOF() ) {
		if( files.IsFolder() ) {
			if( readFolders && !files.PathFileID.IsNull() )
				folderDates[(int64_t) files.PathFileID] = files.DateTime;
		}
		else if( readFiles ) {
			FileListEntry entry;
			entry.name = files.FileName;
			entry.size = files.FileSize;
			entry.date = files.DateTime;
			fileEntries.push_back( entry );
		}
		files.DBNextRow();
	}
}

// writes the content of a folder: its subfolders and its files (each
// optionally), then the subfolders recursively when asked to
static void ListFolderContent( int64_t volumeID, int64_t folderID, const wxString& folderPath, bool recursive, bool showFolders, bool showFiles, CCliListWriter& out ) {
	std::vector<std::pair<int64_t, wxString> > subfolders;
	std::map<int64_t, wxDateTime> folderDates;
	std::vector<FileListEntry> fileEntries;
	ReadFolderEntries( volumeID, folderID, recursive || showFolders, showFiles, subfolders, folderDates, fileEntries );

	const wxString sep( wxFileName::GetPathSeparator() );
	if( showFolders ) {
		for( size_t i = 0; i < subfolders.size(); i++ ) {
			wxDateTime date;
			std::map<int64_t, wxDateTime>::const_iterator it = folderDates.find( subfolders[i].first );
			if( it != folderDates.end() )
				date = it->second;
			out.WriteEntry( JoinPath( folderPath, subfolders[i].second ) + sep, subfolders[i].second + sep, true, 0, date );
		}
	}

	if( showFiles ) {
		for( size_t i = 0; i < fileEntries.size(); i++ )
			out.WriteEntry( JoinPath( folderPath, fileEntries[i].name ), fileEntries[i].name, false, fileEntries[i].size, fileEntries[i].date );
	}

	if( recursive ) {
		for( size_t i = 0; i < subfolders.size(); i++ )
			ListFolderContent( volumeID, subfolders[i].first, JoinPath( folderPath, subfolders[i].second ), recursive, showFolders, showFiles, out );
	}
}

// resolves a folder path inside a volume; returns its path ID, or -1 when it
// does not exist. fullPath receives the canonical full path.
static int64_t FindFolderID( int64_t volumeID, const wxString& volumePath, const wxString& folderPath, wxString& fullPath ) {
	// the root folder of the volume
	int64_t rootID = -1;
	{
		CPaths root;
		root.DBStartQueryListPaths( volumeID, CNullableLong() );
		while( !root.IsEOF() ) {
			if( rootID < 0 )
				rootID = (int64_t) root.PathID;
			root.DBNextRow();
		}
	}
	if( rootID < 0 )
		return -1;

	// an absolute path is taken relative to the volume path
	wxString rel = folderPath;
	if( wxIsAbsolutePath( rel ) ) {
		// DirName: the last component is a directory, not a file name
		wxFileName relative = wxFileName::DirName( rel );
		if( !relative.MakeRelativeTo( volumePath ) )
			return -1;
		rel = relative.GetPath();
	}

	// walk down one folder at a time; ".." goes back up
	std::vector<int64_t> chain;
	std::vector<wxString> names;
	chain.push_back( rootID );
	names.push_back( wxEmptyString );
	wxStringTokenizer tokenizer( rel, wxString( wxT("/") ) + wxFileName::GetPathSeparator() );
	while( tokenizer.HasMoreTokens() ) {
		const wxString part = tokenizer.GetNextToken();
		if( part.empty() || part == wxT(".") )
			continue;
		if( part == wxT("..") ) {
			if( chain.size() > 1 ) {
				chain.pop_back();
				names.pop_back();
			}
			continue;
		}

		int64_t childID = -1;
		wxString childName;
		std::vector<std::pair<int64_t, wxString> > subfolders;
		ReadSubfolders( volumeID, chain.back(), subfolders );
		for( size_t i = 0; i < subfolders.size() && childID < 0; i++ ) {
			if( subfolders[i].second.IsSameAs( part, wxFileName::IsCaseSensitive() ) ) {
				childID = subfolders[i].first;
				childName = subfolders[i].second;
			}
		}
		if( childID < 0 )
			return -1;
		chain.push_back( childID );
		names.push_back( childName );
	}

	fullPath = volumePath;
	for( size_t i = 1; i < names.size(); i++ )
		fullPath = JoinPath( fullPath, names[i] );
	return chain.back();
}

// resolves a virtual folder path (folder names separated by "/" or "\");
// returns its path id, or -1 when it does not exist
static int64_t FindVirtualFolderID( const wxString& folderPath ) {
	if( folderPath.empty() )
		return -1;
	wxStringTokenizer tokenizer( folderPath, wxString( wxT("/") ) + wxFileName::GetPathSeparator() );
	std::vector<wxString> parts;
	while( tokenizer.HasMoreTokens() ) {
		const wxString part = tokenizer.GetNextToken();
		if( !part.empty() && part != wxT(".") )
			parts.push_back( part );
	}
	if( parts.empty() )
		return -1;

	int64_t current = -1;
	for( size_t i = 0; i < parts.size(); i++ ) {
		CVirtualPaths paths;
		CNullableLong father;
		if( current >= 0 )
			father = CNullableLong( current );
		paths.DBStartQueryListPaths( father );
		int64_t found = -1;
		while( !paths.IsEOF() ) {
			if( paths.PathName.IsSameAs( parts[i], wxFileName::IsCaseSensitive() ) )
				found = (int64_t) paths.PathID;
			paths.DBNextRow();
		}
		if( found < 0 )
			return -1;
		current = found;
	}
	return current;
}

// the folder data needed to rebuild a physical path
struct FolderInfo {
	int64_t fatherID;
	int64_t volumeID;
	wxString name;
};

// rebuilds the full physical path of a folder from the loaded folder data
static wxString GetPhysicalPath( int64_t pathID, const std::map<int64_t, FolderInfo>& folders,
	const std::map<int64_t, wxString>& volumePaths, std::map<int64_t, wxString>& cache ) {
	std::map<int64_t, wxString>::const_iterator cached = cache.find( pathID );
	if( cached != cache.end() )
		return cached->second;

	std::vector<wxString> names;
	int64_t volumeID = 0;
	int64_t current = pathID;
	while( current > 0 ) {
		std::map<int64_t, FolderInfo>::const_iterator folder = folders.find( current );
		if( folder == folders.end() )
			break;
		// the root row is the volume itself: its name is already the last
		// part of the volume's physical path (the GUI path logic agrees)
		if( folder->second.fatherID != 0 )
			names.push_back( folder->second.name );
		volumeID = folder->second.volumeID;
		current = folder->second.fatherID;
	}

	wxString fullPath;
	std::map<int64_t, wxString>::const_iterator volume = volumePaths.find( volumeID );
	if( volume != volumePaths.end() )
		fullPath = volume->second;
	for( size_t i = names.size(); i > 0; i-- )
		fullPath = JoinPath( fullPath, names[i - 1] );

	cache[pathID] = fullPath;
	return fullPath;
}

// true if path is folder itself or is inside it (an empty folder: everything)
static bool PathIsInside( const wxString& path, const wxString& folder ) {
	if( folder.empty() )
		return true;
	if( path == folder )
		return true;
	wxString prefix = folder;
	if( !prefix.EndsWith( wxFileName::GetPathSeparator() ) )
		prefix += wxFileName::GetPathSeparator();
	return path.StartsWith( prefix );
}

// writes one CSV line to the file stream, or to stdout when out is NULL
static void WriteCsvLine( wxTextOutputStream* out, const wxString& line ) {
	if( out != NULL )
		*out << line << endl;
	else
		CUtils::MsgStdout( line );
}

// writes the CSV rows of a virtual folder and its subfolders, with the GUI's
// virtual export columns (name, size, ext, date, physical path, description)
static void ExportVirtualFolderRows( wxTextOutputStream* out, const wxString& separator, int64_t virtualFolderID ) {
	CVirtualFiles files;
	files.DBStartQueryListFiles( virtualFolderID );
	while( !files.IsEOF() ) {
		if( !files.IsFolder() ) {
			wxString row = FormatStringForCSV( files.FileName ) + separator
				+ files.FileSize.ToString() + separator
				+ FormatStringForCSV( files.FileExt ) + separator;
			if( files.DateTime.IsValid() )
				row += files.DateTime.FormatISOCombined( ' ' );
			row += separator;
			row += FormatStringForCSV( files.FullPhysicalPath ) + separator
				+ FormatStringForCSV( files.FileDescription );
			WriteCsvLine( out, row );
		}
		files.DBNextRow();
	}

	CVirtualPaths paths;
	paths.DBStartQueryListPaths( CNullableLong( virtualFolderID ) );
	while( !paths.IsEOF() ) {
		ExportVirtualFolderRows( out, separator, (int64_t) paths.PathID );
		paths.DBNextRow();
	}
}

// writes the CSV rows of a folder and of its subfolders
static void ExportFolderRows( wxTextOutputStream* out, const wxString& separator,
	int64_t volumeID, int64_t folderID, const wxString& volumeName, const wxString& folderPath ) {
	CFiles files;
	files.DBStartQueryListFiles( folderID );
	while( !files.IsEOF() ) {
		if( !files.IsFolder() ) {
			wxString row = FormatStringForCSV( volumeName ) + separator
				+ FormatStringForCSV( folderPath ) + separator
				+ FormatStringForCSV( files.FileName ) + separator
				+ files.FileSize.ToString() + separator
				+ FormatStringForCSV( files.FileExt ) + separator;
			if( files.DateTime.IsValid() )
				row += files.DateTime.FormatISOCombined( ' ' );
			row += separator;
			row += FormatStringForCSV( files.FileDescription );
			WriteCsvLine( out, row );
		}
		files.DBNextRow();
	}

	std::vector<std::pair<int64_t, wxString> > subfolders;
	ReadSubfolders( volumeID, folderID, subfolders );
	for( size_t i = 0; i < subfolders.size(); i++ )
		ExportFolderRows( out, separator, volumeID, subfolders[i].first, volumeName, JoinPath( folderPath, subfolders[i].second ) );
}

// writes the CSV rows of one volume, or of one folder inside it
static void ExportVolume( wxTextOutputStream* out, const wxString& separator, int64_t volumeID, int64_t folderID, const wxString& folderPath ) {
	CVolumes volume( volumeID );
	const wxString volumeName = volume.VolumeName;
	if( folderID >= 0 ) {
		ExportFolderRows( out, separator, volumeID, folderID, volumeName, folderPath );
		return;
	}

	std::vector<int64_t> rootIDs;
	CPaths root;
	root.DBStartQueryListPaths( volumeID, CNullableLong() );
	while( !root.IsEOF() ) {
		rootIDs.push_back( (int64_t) root.PathID );
		root.DBNextRow();
	}
	for( size_t i = 0; i < rootIDs.size(); i++ )
		ExportFolderRows( out, separator, volumeID, rootIDs[i], volumeName, wxEmptyString );
}


// appends a log line before the full definition used by RunCliCommand, so
// early command line exits can be logged too
static void AppendLogLine( const wxString& logFile, const wxString& text );

/*!
 * Constructor for CVvvApp
 */

CVvvApp::CVvvApp()
{
    Init();
}

/*!
 * Member initialisation 
 */

void CVvvApp::Init()
{
////@begin CVvvApp member initialisation
////@end CVvvApp member initialisation
	mainWindow = NULL;
	m_headlessCli = false;
	m_HelpController = NULL;
}
/*!
 * Initialisation for CVvvApp
 */

bool CVvvApp::OnInit()
{    
#if defined(__WXMSW__) && defined(VVV_CONSOLE_ENTRY)
	EnableConsoleUtf8();
#endif
	g_startupDir = wxGetCwd();

#ifdef __WXMAC__
	// in OSX we cannot know which will be the current working directory (depends on how we started the program)
	// but the firebird embedded database (used the way we use it) needs the current working directory to be same as the executable file so we set it accordingly
	wxSystemOptions::SetOption( wxT("mac.listctrl.always_use_generic"), 1 );
	wxString appPath = wxStandardPaths::Get().GetExecutablePath();
	wxFileName fn( appPath );
	appPath = fn.GetPath();
	wxSetWorkingDirectory( appPath );

	// Firebird 5 embedded finds its root (plugins/libEngine13, firebird.msg, intl) through FIREBIRD
	wxSetEnv( wxT("FIREBIRD"), wxStandardPaths::Get().GetResourcesDir() + wxT("/firebird") );

	s_macHelpMenuTitleName = _("&Help");
#endif	

	// sets the config object
	SetVendorName(wxT("VVV"));
	// the config location stays "VVV" so existing settings keep working;
	// the display name is what the user sees
	SetAppName(wxT("VVV"));
	SetAppDisplayName(wxT("eVVVolved"));

	// parse the command line
	m_CatalogName = wxEmptyString;
	m_SettingsFileName = wxEmptyString;
	m_DefaultDataFolder = wxEmptyString;
	m_CliCommand = cliNoCommand;
	m_CliVolumeName = wxEmptyString;
	m_CliNewName = wxEmptyString;
	m_CliVolumePath = wxEmptyString;
	m_CliSearchText = wxEmptyString;
	m_CliSearchMode = wxEmptyString;
	m_CliOutputFile = wxEmptyString;
	m_CliSeparator = wxEmptyString;
	m_CliNoHeaders = false;
	m_CliBackupFile = wxEmptyString;
	m_CliTargetFile = wxEmptyString;
	m_CliVirtualPath = wxEmptyString;
	m_CliFormat = wxEmptyString;
	m_CliLogFile = wxEmptyString;
	m_CliQuiet = false;
	m_CliNoAudio = false;
	m_CliRecursive = false;
	m_CliFolders = false;
	m_CliNoFiles = false;
	m_CliPlain = false;
	m_ShellQuiet = false;
	m_ShellLogFile = wxEmptyString;
	m_CliEarlyExitCode = -1;	// no early exit: start the GUI

	const RawCliScan rawScan = ScanRawCliArgs( argc, argv );
	CliCommand rawCliCommand = cliNoCommand;
	for( size_t i = 0; i < rawScan.positionals.size(); i++ ) {
		const CliCommand candidate = CommandFromName( rawScan.positionals[i] );
		if( candidate != cliNoCommand ) {
			rawCliCommand = candidate;
			break;
		}
	}
	const wxString earlyLogFile = ResolveCliPath( rawScan.logFile );
	const wxString earlyCommandName = CommandName( rawCliCommand );
	auto finishEarlyExit = [&]( int exitCode ) -> bool {
		if( !earlyLogFile.empty() ) {
			AppendLogLine( earlyLogFile, wxDateTime::Now().FormatISOCombined( ' ' )
				+ wxT(" ") + earlyCommandName + wxT(": start") );
			AppendLogLine( earlyLogFile, wxDateTime::Now().FormatISOCombined( ' ' )
				+ wxT(" ") + earlyCommandName + wxT(": exit ") + CUtils::long2string( exitCode ) );
		}
		m_CliEarlyExitCode = exitCode;
		return true;
	};

	// command line errors go to stderr: the default GUI message output would
	// open a message box that a script can neither see nor close; the text is
	// written as UTF-8 like the other command line output
	wxMessageOutput::Set( new wxMessageOutputStderr( stderr, wxConvUTF8 ) );

	wxCmdLineParser cmdParser( g_cmdLineDesc, argc, argv );
	cmdParser.AddUsageText( _(
		"\nCommands (without a command the program starts with the graphical interface):\n"
		"  update  <catalog> <volume name> <volume path>\n"
		"          updates the content of a volume\n"
		"  catalog <catalog> <volume path> [--volume-name <volume name>]\n"
		"          adds a new volume to the catalog\n"
		"  remove  <catalog> <volume name>\n"
		"          removes a volume from the catalog (the files on disk are kept)\n"
		"  rename  <catalog> <old volume name> <new volume name>\n"
		"          renames a volume\n"
		"  info    <catalog> [volume name]\n"
		"          shows information about the catalog or a volume\n"
		"  list    <catalog> [volume name] [path]\n"
		"          lists the volumes, or the content of a volume folder\n"
		"  search  <catalog> <text> [--volume <volume name>] [--path <folder>] [--mode <mode>]\n"
		"          searches the file names, with the same syntax as the GUI search box\n"
		"  export  <catalog> [volume name] [path]\n"
		"          exports the catalog, a volume or a folder to CSV\n"
		"  backup  <catalog> <backup file>\n"
		"          backs up the catalog\n"
		"  restore <backup file> <catalog>\n"
		"          restores a backup into a new catalog\n"
		"  compact <catalog>\n"
		"          rebuilds the catalog, removing unused space\n"
		"  convert <catalog>\n"
		"          converts a VVV 1.5 catalog to the current format\n"
		"  shell   <catalog>\n"
		"          runs commands interactively, one per line (on Windows use\n"
		"          vvvc.exe for interactive input)\n" ) );
	int res;
	{
		wxLogNull log;
		res = cmdParser.Parse( false );
	}
	if( res == -1 || cmdParser.Found( wxT("help") ) ) {
		// a known command with -h gets its own detailed help
		for( size_t i = 0; i < cmdParser.GetParamCount(); i++ ) {
			const wxString cmdHelp = CommandHelp( CommandFromName( cmdParser.GetParam( i ) ) );
			if( !cmdHelp.empty() ) {
				CUtils::MsgStdout( cmdHelp );
				return finishEarlyExit( 0 );
			}
		}
		CUtils::MsgStdout( cmdParser.GetUsageString() );
		return finishEarlyExit( 0 );
	}
	if( res > 0 ) {
		CUtils::MsgStderr( _("An error happened while parsing the command line") );
		CUtils::MsgStderr( cmdParser.GetUsageString() );
		return finishEarlyExit( 1 );
	}
	if( cmdParser.Found( wxT("version") ) ) {
		CUtils::MsgStdout( CUtils::GetApplicationName() + wxT(" ") + CUtils::GetApplicationVersion() );
		return finishEarlyExit( 0 );
	}
	// "vvv <command> -h" prints the detailed help for that command without
	// needing a catalog (wxCmdLineParser handles "-h" alone above)
	if( cmdParser.GetParamCount() > 0 ) {
		const CliCommand cmd = CommandFromName( cmdParser.GetParam( 0 ) );
		const wxString cmdHelp = CommandHelp( cmd );
		if( !cmdHelp.empty() && ( cmdParser.Found( wxT("help") ) || cmdParser.Found( wxT("h") ) ) ) {
			CUtils::MsgStdout( cmdHelp );
			return finishEarlyExit( 0 );
		}
	}
	{
		// the first parameter is either a command or the catalog to open in the GUI
		const size_t paramCount = cmdParser.GetParamCount();
		size_t paramIndex = 0;
		if( paramCount > 0 ) {
			m_CliCommand = CommandFromName( cmdParser.GetParam( 0 ) );
			if( m_CliCommand != cliNoCommand )
				paramIndex = 1;
		}

		if( m_CliCommand == cliNoCommand ) {
			// no command: an optional catalog name is opened in the GUI
			// (a typo like "vvv updat catalog ..." cannot be a catalog open:
			// extra parameters would be ignored, so report the unknown command)
			if( paramCount > 1 ) {
				CUtils::MsgStderr( _("Unknown command: ") + cmdParser.GetParam( 0 ) );
				CUtils::MsgStderr( cmdParser.GetUsageString() );
				return finishEarlyExit( 1 );
			}
			// keep the name as typed: a server catalog is a server-side path
			// or alias, and resolving it on this machine would be wrong
			if( paramCount > 0 )
				m_CatalogName = cmdParser.GetParam( 0 );
			if( rawScan.hasCommandOnlyOption ) {
				// the invocation was classified as a command line run: report
				// the command option used without a command instead of
				// silently opening the GUI
				wxString paramError = ReadCommandParameters( cmdParser, cmdParser.GetParamCount() );
				if( paramError.empty() )
					paramError = _("The command line options can only be used with a command");
				CUtils::MsgStderr( paramError );
				CUtils::MsgStderr( cmdParser.GetUsageString() );
				return finishEarlyExit( 1 );
			}
		}
		else {
			// the first parameter of most commands is the catalog to open;
			// restore creates its catalog and convert replaces an old one that
			// cannot be opened, so nothing is opened for them
			if( m_CliCommand != cliRestore && m_CliCommand != cliConvert ) {
				if( paramCount > paramIndex )
					m_CatalogName = cmdParser.GetParam( paramIndex );
				paramIndex++;
			}

			wxString paramError = ReadCommandParameters( cmdParser, paramIndex );
			if( !paramError.empty() ) {
				CUtils::MsgStderr( paramError );
				CUtils::MsgStderr( cmdParser.GetUsageString() );
				return finishEarlyExit( 1 );
			}


			// no GUI is shown in this mode: send log messages to stderr
			// instead of a message box, so scripts can see what went wrong
			delete wxLog::SetActiveTarget( new wxLogStderr() );
			CUtils::SetCommandLineMode( true );
		}

		m_SettingsFileName = wxEmptyString;
		m_DefaultDataFolder = wxEmptyString;
		if( cmdParser.Found( wxT("s"), &m_SettingsFileName ) ) {
			if( !wxIsAbsolutePath(m_SettingsFileName) ) {
				// the path must be relative to the application's path
				wxString appPath = wxStandardPaths::Get().GetExecutablePath();
				wxFileName tmp(appPath );
				appPath = tmp.GetPath();	// removes the program's name
				wxFileName fn( m_SettingsFileName );
				fn.MakeAbsolute( appPath );
				m_SettingsFileName = fn.GetFullPath();
			}
		}
		if( cmdParser.Found( wxT("d"), &m_DefaultDataFolder ) ) {
			if( !wxIsAbsolutePath(m_DefaultDataFolder) ) {
				// the path must be relative to the application's path
				wxString appPath = wxStandardPaths::Get().GetExecutablePath();
				wxFileName tmp(appPath );
				appPath = tmp.GetPath();	// removes the program's name
				wxFileName fn( m_DefaultDataFolder );
				fn.MakeAbsolute( appPath );
				m_DefaultDataFolder = fn.GetFullPath();
			}
		}
	}

	// if a settings file name has been passed as an option, create the corresponding config object
	if( !m_SettingsFileName.empty() ) {
		wxConfigBase *pConfig = new wxFileConfig( wxEmptyString, wxEmptyString, m_SettingsFileName );
		wxConfigBase::Set( pConfig );
	}

	// setup the locale
	{
#ifdef __WXMAC__
		wxString languagePath = wxStandardPaths::Get().GetResourcesDir();
		wxString sep(wxFileName::GetPathSeparator());
		if( !languagePath.EndsWith(sep) ) {
			languagePath = languagePath + sep;
		}
		languagePath = languagePath + wxT("languages");
#else
		wxString languagePath = wxStandardPaths::Get().GetExecutablePath();
		wxFileName fn(languagePath);
		wxString path = fn.GetPath( wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR );
		languagePath = path + wxT("languages");
#endif
		m_locale.AddCatalogLookupPathPrefix( languagePath );
	}
	
    wxLanguage lang = GetUILanguage();
	m_locale.Init( lang );
	m_locale.AddCatalog( wxT("vvv") );
#if defined(__WXMSW__) && defined(VVV_CONSOLE_ENTRY)
	// m_locale.Init calls setlocale, which resets the console code page
	EnableConsoleUtf8();
#endif
#ifdef __WXGTK__
	if( m_headlessCli ) {
		// wxLocale may reset the converters; command line runs always use
		// UTF-8 for native file names and arguments
		wxConvCurrent = &wxConvUTF8;
		wxConvFileName = &wxConvUTF8;
	}
#endif


	//	if( m_locale.Init(wxLANGUAGE_DEFAULT, wxLOCALE_LOAD_DEFAULT | wxLOCALE_CONV_ENCODING) ) {
	//if( m_locale.Init(wxLANGUAGE_DEFAULT, wxLOCALE_CONV_ENCODING) ) {
	//	// read from the settings if we must use the localized translation
	//	// the same code is used when all settigns are read: we need this info now so I duplicated some code
	//	wxConfigBase *pConfig = wxConfigBase::Get();
	//	pConfig->SetPath(wxT("/Settings"));
	//	bool forceEnglish;
	//	pConfig->Read( wxT("ForceEnglish"), &forceEnglish, false );
	//	if( !forceEnglish ) {
	//		m_locale.AddCatalog( wxT("wxstd") );
	//		m_locale.AddCatalog( wxT("vvv") );
	//	}
	//}

	if( m_CliEarlyExitCode >= 0 || m_CliCommand != cliNoCommand )
		return true;	// no main window: OnRun runs the command or returns the early exit code

	// GUI-only initialization happens after the headless return, so command
	// line runs never touch the toolkit-specific GUI classes
	wxFileSystem::AddHandler( new wxZipFSHandler );
	m_HelpController = new wxHtmlHelpController( wxHF_TOOLBAR | wxHF_CONTENTS | wxHF_SEARCH | wxHF_BOOKMARKS | wxHF_PRINT );
//	m_HelpController = new wxHelpController;
	m_HelpController->Initialize( CUtils::GetHelpFileName() );

#if wxUSE_XPM
	wxImage::AddHandler(new wxXPMHandler);
#endif
#if wxUSE_LIBPNG
	wxImage::AddHandler(new wxPNGHandler);
#endif
#if wxUSE_LIBJPEG
	wxImage::AddHandler(new wxJPEGHandler);
#endif
#if wxUSE_GIF
	wxImage::AddHandler(new wxGIFHandler);
#endif

	// apply the saved appearance before the first window is created: on MSW
	// wxWidgets has to know about dark mode before the main window exists
	long appearance = 0;
	if( wxConfigBase::Get() != NULL )
		wxConfigBase::Get()->Read( wxT("/Settings/Appearance"), &appearance, 0 );
	CUtils::ApplyAppearance( (int) appearance );

	try {
        mainWindow = new CMainFrame( NULL, CMainFrame::ID_MAIN_FRAME );
	}
	catch( CDataErrorException& e ) {
		wxString s;
		if( e.GetErrorCause() == CDataErrorException::ecServerNotFound )
			s = _("Unable to connect to the server\n\n");
		else
			s = _("An unexpected error has occurred. Here is a description of the error:\n\n");
		s += CUtils::std2wx( e.what() );
		// wxLogError has no visible target this early in the GUI startup, so the
		// user would only see the program disappear. MsgErr shows a dialog (or
		// writes to stderr in command-line mode).
		CUtils::MsgErr( s );
		return false;
	}
	catch( IBPP::Exception& e ) {
		wxString s = _("An unexpected error has occurred. Here is a description of the error:\n\n");
		s += CUtils::std2wx( e.ErrorMessage() );
		CUtils::MsgErr( s );
		return false;
	}
	catch( ... ) {
		wxString s = _("An unexpected error has occurred. This application will be terminated");
		CUtils::MsgErr( s );
		return false;
	}

	return true;
}

/*!
 * Cleanup for CVvvApp
 */
int CVvvApp::OnExit()
{    
	CBaseDB *db = CBaseDB::GetDatabase();
	if( db != NULL ) {
		// a catalog edited during this session is stored read-only again, so
		// the next open (and any file sync) does not see changes; if this
		// fails the next start repairs the flag
		try {
			if( !db->IsReadOnly() )
				db->SetReadOnly( true );
		}
		catch( ... ) {
		}
		CBaseDB::GetDatabase()->Disconnect();
		CBaseDB::DeleteFirebirdDatabase();
	}

	delete m_HelpController;
	m_HelpController = NULL;

////@begin CVvvApp cleanup
#ifdef __WXGTK__
	if( m_headlessCli )
		return wxAppConsole::OnExit();
#endif
	return wxApp::OnExit();
////@end CVvvApp cleanup
}

// derived to add exception handling
int CVvvApp::OnRun() {

	if( m_CliEarlyExitCode >= 0 ) {
		// help, version or a command-line error: nothing to run
		return m_CliEarlyExitCode;
	}

	if( m_CliCommand != cliNoCommand ) {
		// run the command without showing a GUI and return
		try {
			return RunCliCommand();
		}
		catch( CDataErrorException& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
			return 2;
		}
		catch( IBPP::Exception& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.ErrorMessage() ) );
			return 2;
		}
		catch( std::exception& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
			return 3;
		}
		catch( ... ) {
			CUtils::MsgStderr( _( "An unexpected error has occurred." ) );
			return 3;
		}
	}
	
	mainWindow->Show(true);
	mainWindow->SendSizeEvent();
	try {
		return wxApp::OnRun();
	}
	catch( CDataErrorException& e ) {
		wxString s;
		if( e.GetErrorCause() == CDataErrorException::ecServerNotFound )
			s = _("Unable to connect to the server\n\n");
		else
			s = _("An unexpected error has occurred. Here is a description of the error:\n\n");
		s += CUtils::std2wx( e.what() );
		wxLogError( wxT("%s"), s.c_str() );
		return 3;
	}
	catch( IBPP::Exception& e ) {
		wxString s = _("An unexpected error has occurred. Here is a description of the error:\n\n");
		s += CUtils::std2wx( e.ErrorMessage() );
		wxLogError( wxT("%s"), s.c_str() );
		return 3;
	}
	catch( ... ) {
		wxString s = _("An unexpected error has occurred. This application will be terminated");
		wxLogError( wxT("%s"), s.c_str() );
		return 3;
	}
}

bool CVvvApp::OnExceptionInMainLoop() {

	try {
		throw;
	}
    catch (const std::exception& e) {
		wxString msg = _("An unexpected error has happened. Here is a description of the error:\n\n");
		msg += CUtils::std2wx(e.what());
		wxLogError( wxT("%s"), msg.c_str() );
    }
	return false;
}


CVvvApp::CliCommand CVvvApp::CommandFromName( const wxString& name ) {
	if( name == wxT("update") ) return cliUpdateVolume;
	if( name == wxT("catalog") ) return cliCatalogVolume;
	if( name == wxT("remove") ) return cliRemoveVolume;
	if( name == wxT("rename") ) return cliRenameVolume;
	if( name == wxT("info") ) return cliInfo;
	if( name == wxT("list") ) return cliList;
	if( name == wxT("search") ) return cliSearch;
	if( name == wxT("export") ) return cliExport;
	if( name == wxT("backup") ) return cliBackup;
	if( name == wxT("restore") ) return cliRestore;
	if( name == wxT("compact") ) return cliCompact;
	if( name == wxT("convert") ) return cliConvert;
	if( name == wxT("shell") ) return cliShell;
	return cliNoCommand;
}

wxString CVvvApp::CommandHelp( CliCommand cmd ) {
	const wxString prog = CliProgramName();
	switch( cmd ) {
		case cliUpdateVolume:
			return wxString::Format( _( "Usage: %s update <catalog> <volume name> <volume path> [--no-audio]\n\n"
				"Updates the content of an existing volume. The volume is identified by its\n"
				"name in the catalog; the path is the location on disk. By default audio\n"
				"metadata is cataloged; --no-audio skips it." ), prog.c_str() );
		case cliCatalogVolume:
			return wxString::Format( _( "Usage: %s catalog <catalog> <volume path> [--volume-name <volume name>] [--no-audio]\n\n"
				"Adds a new volume to the catalog. The name defaults to the volume label\n"
				"(Windows) or the last part of the path. --no-audio skips audio metadata." ), prog.c_str() );
		case cliRemoveVolume:
			return wxString::Format( _( "Usage: %s remove <catalog> <volume name>\n\n"
				"Removes a volume and its recorded paths/files from the catalog. Files on\n"
				"disk are never touched. Fails if any of its files are used in the virtual\n"
				"view." ), prog.c_str() );
		case cliRenameVolume:
			return wxString::Format( _( "Usage: %s rename <catalog> <old volume name> <new volume name>\n\n"
				"Changes the name of an existing volume." ), prog.c_str() );
		case cliInfo:
			return wxString::Format( _( "Usage: %s info <catalog> [volume name] [--format text|json|csv]\n\n"
				"Shows catalog information (file, database version, volume count) or, with\n"
				"a volume name, its ID, path, description, dates and free/total space\n"
				"snapshot. The json and csv formats use English field names; space values\n"
				"are byte counts and the database version is a plain number." ), prog.c_str() );
		case cliList:
			return wxString::Format( _( "Usage: %s list <catalog> [volume name] [path] [-r] [--folders] [--no-files] [--plain] [--format text|json|csv]\n\n"
				"Without a volume name, lists the volumes (--plain prints their names only).\n"
				"With one, lists the content of a folder: the default text listing shows\n"
				"size in bytes, modification time and full path; --plain prints one full path\n"
				"per line. The path is relative to the volume root or absolute under the\n"
				"volume's stored path. -r includes subfolders; --folders adds folder entries\n"
				"(trailing separator, size <DIR>); --no-files lists only folders (implies\n"
				"--folders). json and csv rows have the fields path, size (byte count, null\n"
				"for folders) and modified. --plain cannot be combined with json or csv." ), prog.c_str() );
		case cliSearch:
			return wxString::Format( _( "Usage: %s search <catalog> <text> [--volume <name>] [--path <folder>] [--mode equal|starts-with|contains] [--format text|json|csv]\n\n"
				"Searches file names with the GUI search syntax: words are OR'd, +word is\n"
				"required, -word excludes and \"quoted sentence\" matches a phrase. Folders\n"
				"are not matched. --mode defaults to contains; --volume and --path restrict\n"
				"the scope. A search text starting with '-' must follow '--'." ), prog.c_str() );
		case cliExport:
			return wxString::Format( _( "Usage: %s export <catalog> [volume name] [path] [--output <file>] [--separator <sep>] [--no-headers]\n"
				"       %s export <catalog> --virtual <folder> [--output <file>] [--separator <sep>] [--no-headers]\n\n"
				"Exports the whole catalog, one volume or one folder subtree to CSV with\n"
				"the GUI's columns (volume, path, name, size, ext, date, description).\n"
				"--virtual exports a virtual folder (folder path with / between levels)\n"
				"with the GUI's virtual columns (name, size, ext, date, physical path,\n"
				"description) instead of a physical volume. The separator is ',' (the\n"
				"default), 'tab' for a TAB or '|'; --output writes a file with a UTF-8 BOM for Excel\n"
				"instead of stdout (an existing file is overwritten after the scope has\n"
				"been checked)." ), prog.c_str(), prog.c_str() );
		case cliBackup:
			return wxString::Format( _( "Usage: %s backup <catalog> <backup file>\n\n"
				"Writes a backup of the catalog. Refuses to overwrite an existing file." ), prog.c_str() );
		case cliRestore:
			return wxString::Format( _( "Usage: %s restore <backup file> <catalog>\n\n"
				"Creates a new local catalog from a backup file. The target file must not\n"
				"exist." ), prog.c_str() );
		case cliCompact:
			return wxString::Format( _( "Usage: %s compact <catalog>\n\n"
				"Rebuilds the catalog to reclaim unused space after verifying the row\n"
				"counts. The old file is kept as <name>.pre-compact.bak." ), prog.c_str() );
		case cliConvert:
			return wxString::Format( _( "Usage: %s convert <catalog>\n\n"
				"Converts a VVV 1.5 catalog to the current format in place, after verifying\n"
				"the row counts. The old file is kept as <name>-vvv15.vvv." ), prog.c_str() );
		case cliShell:
			return wxString::Format( _( "Usage: %s shell <catalog>\n\n"
				"Runs the commands interactively against one open catalog (on Windows use\n"
				"vvvc.exe). Browse built-ins: cd, ls (dir), pwd. Tab completes commands,\n"
				"options, volumes and folders; Up/Down recall previous lines. exit or quit\n"
				"leaves the shell. In the shell the catalog is already open, so commands\n"
				"omit it." ), prog.c_str() );
		default:
			return wxEmptyString;
	}
}

wxString CVvvApp::CommandName( CliCommand cmd ) {
	switch( cmd ) {
		case cliUpdateVolume: return wxT("update");
		case cliCatalogVolume: return wxT("catalog");
		case cliRemoveVolume: return wxT("remove");
		case cliRenameVolume: return wxT("rename");
		case cliInfo: return wxT("info");
		case cliList: return wxT("list");
		case cliSearch: return wxT("search");
		case cliExport: return wxT("export");
		case cliBackup: return wxT("backup");
		case cliRestore: return wxT("restore");
		case cliCompact: return wxT("compact");
		case cliConvert: return wxT("convert");
		case cliShell: return wxT("shell");
		default: return wxT("none");
	}
}

// appends one line to the log file; a log problem must not break the command,
// so failures are ignored
static void AppendLogLine( const wxString& logFile, const wxString& text ) {
	if( logFile.empty() )
		return;
	wxFFile log( logFile, "ab" );
	if( !log.IsOpened() )
		return;
	log.Write( text + wxT("\n"), wxConvUTF8 );
}

int CVvvApp::RunCliCommand() {
	// scheduled runs keep a log of what ran and how it ended; the log file is
	// saved here because a shell changes m_CliLogFile for its single lines
	const wxString commandName = CommandName( m_CliCommand );
	const wxString logFile = ResolveCliPath( m_CliLogFile );
	AppendLogLine( logFile, wxDateTime::Now().FormatISOCombined( ' ' ) + wxT(" ") + commandName + wxT(": start") );

	int exitCode;
	try {
		exitCode = ExecuteCliCommand();
	}
	catch( CDataErrorException& e ) {
		CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
		exitCode = 2;
	}
	catch( IBPP::Exception& e ) {
		CUtils::MsgStderr( CUtils::std2wx( e.ErrorMessage() ) );
		exitCode = 2;
	}
	catch( std::exception& e ) {
		CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
		exitCode = 3;
	}
	catch( ... ) {
		CUtils::MsgStderr( _( "An unexpected error has occurred." ) );
		exitCode = 3;
	}

	AppendLogLine( logFile, wxDateTime::Now().FormatISOCombined( ' ' ) + wxT(" ") + commandName
		+ wxT(": exit ") + CUtils::long2string( exitCode ) );
	return exitCode;
}

int CVvvApp::ExecuteCliCommand() {
	// resolve relative file paths against the directory the command was
	// started from (on macOS the working directory is the app folder)
	m_CliBackupFile = ResolveCliPath( m_CliBackupFile );
	m_CliTargetFile = ResolveCliPath( m_CliTargetFile );
	m_CliOutputFile = ResolveCliPath( m_CliOutputFile );
	if( m_CliCommand == cliRestore ) {
		// restore creates the catalog: no database is open
		return CliRestore();
	}
	if( m_CliCommand == cliConvert ) {
		// convert replaces an old catalog that this version cannot open
		return CliConvert();
	}
	// command line commands need the database only, not the main window: open
	// the catalog here, inside the exception handling of RunCliCommand, so an
	// open failure is reported and logged with the command's exit code
	if( CBaseDB::GetDatabase() == NULL ) {
		m_ConnectionData.LoadFromConfig();
		// a remote server catalog name is a server-side path or alias and
		// must not be resolved on this computer
		if( !m_ConnectionData.connectToServer )
			m_CatalogName = ResolveCliPath( m_CatalogName );
		if( !OpenCatalogHeadless( m_CatalogName ) )
			return 2;
	}
	switch( m_CliCommand ) {
		case cliUpdateVolume: return CliUpdateVolume();
		case cliCatalogVolume: return CliCatalogVolume();
		case cliRemoveVolume: return CliRemoveVolume();
		case cliRenameVolume: return CliRenameVolume();
		case cliInfo: return CliInfo();
		case cliList: return CliList();
		case cliSearch: return CliSearch();
		case cliExport: return CliExport();
		case cliBackup: return CliBackup();
		case cliCompact: return CliCompact();
		case cliShell: return CliShell();
		default: return 1;
	}
}

bool CVvvApp::OpenCatalogHeadless( const wxString& catalogName ) {
	wxString serverName, userName, password;
	m_ConnectionData.GetConnectionData( serverName, userName, password );

	CBaseDB::CreateFirebirdDatabase( serverName, catalogName, userName, password );
	try {
		CBaseDB::GetDatabase()->Connect();
	}
	catch( CDataErrorException& e ) {
		switch( e.GetErrorCause() ) {
			case CDataErrorException::ecDatabaseNotFound:
				if( !m_ConnectionData.connectToServer && wxFileName::FileExists( catalogName ) )
					CUtils::MsgStderr( _("The catalog could not be opened: ") + catalogName + _(". It may be in use by another program, for example another copy of VVV.") );
				else
					CUtils::MsgStderr( _("Catalog not found: ") + catalogName );
				break;
			case CDataErrorException::ecWrongUsernameOrPassword:
				CUtils::MsgStderr( _("Incorrect username or password for the following database: ") + catalogName );
				break;
			case CDataErrorException::ecCatalogInUse:
				CUtils::MsgStderr( _("The catalog could not be opened: ") + catalogName + _(". It may be in use by another program, for example another copy of VVV.") );
				break;
			case CDataErrorException::ecWrongODS:
				CUtils::MsgStderr( _("This catalog has been created with VVV 1.5 or older and must be converted before this version can open it: ") + catalogName + _("\nUse the convert command to convert it.") );
				break;
			case CDataErrorException::ecServerNotFound:
				if( m_ConnectionData.connectToServer )
					CUtils::MsgStderr( _("Unable to connect to the following server: ") + serverName );
				else
					CUtils::MsgStderr( _("Unable to open the catalog. Please note that you are not connected to a database server so you cannot open a catalog located on another computer in the network.") );
				break;
			default:
				throw;
		}
		CBaseDB::DeleteFirebirdDatabase();
		return false;
	}

	// upgrade the catalog structure if needed (same as CMainFrame::OpenDatabase)
	const int dbVersion = CBaseDB::GetDatabase()->GetDatabaseVersion();
	if( dbVersion < CUtils::GetExpectedDatabaseVersion() ) {
		if( dbVersion < CUtils::GetFirstUnicodeDatabaseVersion() ) {
			CUtils::MsgStderr( _("This catalog has been created with an older version of VVV and must be converted before this version can open it: ") + catalogName + _("\nOpen it with the graphical interface to convert it.") );
			CBaseDB::GetDatabase()->Disconnect();
			CBaseDB::DeleteFirebirdDatabase();
			return false;
		}
		// the upgrade scripts are a local file: a server on another computer
		// cannot open them, so the upgrade has to run on the server
		if( m_ConnectionData.connectToServer && !m_ConnectionData.IsLocalhost() ) {
			CUtils::MsgStderr( _("This catalog needs to be upgraded, but it is on a database server on another computer. Run this command on the server to upgrade it: ") + catalogName );
			CBaseDB::GetDatabase()->Disconnect();
			CBaseDB::DeleteFirebirdDatabase();
			return false;
		}
		if( !wxFileExists( CUtils::GetStructUpdateDbName() ) ) {
			CUtils::MsgStderr( _("This catalog needs to be upgraded, but the file containing the upgrades list is missing: ") + CUtils::GetStructUpdateDbName() );
			CBaseDB::GetDatabase()->Disconnect();
			CBaseDB::DeleteFirebirdDatabase();
			return false;
		}
		CBaseDB::GetDatabase()->UpgradeDatabase( dbVersion );
	}

	// catalogs are stored flagged read-only: opening one to read it does not
	// change the file (see CMainFrame::OpenDatabase for the details)
	if( !m_ConnectionData.connectToServer ) {
		CBaseDB* opened = CBaseDB::GetDatabase();
		if( opened != NULL && !opened->IsReadOnly() ) {
			try {
				opened->SetReadOnly( true );
			}
			catch( CDataErrorException& e ) {
				CUtils::MsgStderr( _("The catalog could not be marked read-only: ") + CUtils::std2wx( e.what() ) + _("\nIt is opened read-write, so changes may be written to the file while it is used.") );
			}
		}
	}
	return true;
}

// reads the parameters of m_CliCommand from cmdParser, starting at
// paramIndex (right after the catalog); returns an error message or an
// empty string
wxString CVvvApp::ReadCommandParameters( wxCmdLineParser& cmdParser, size_t paramIndex ) {
	const size_t paramCount = cmdParser.GetParamCount();
	m_CliNoAudio = cmdParser.Found( wxT("no-audio") );
	m_CliRecursive = cmdParser.Found( wxT("recursive") );
	m_CliFolders = cmdParser.Found( wxT("folders") );
	m_CliNoFiles = cmdParser.Found( wxT("no-files") );
	m_CliPlain = cmdParser.Found( wxT("plain") );
	switch( m_CliCommand ) {
		case cliUpdateVolume:
			// <volume name> <volume path>
			if( paramCount > paramIndex )
				m_CliVolumeName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( paramCount > paramIndex )
				m_CliVolumePath = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		case cliCatalogVolume:
			// <volume path>; the name is optional and comes from --volume-name
			if( paramCount > paramIndex )
				m_CliVolumePath = cmdParser.GetParam( paramIndex );
			paramIndex++;
			{
				wxString volumeName;
				if( cmdParser.Found( wxT("volume-name"), &volumeName ) )
					m_CliVolumeName = volumeName;
			}
			break;
		case cliRemoveVolume:
		case cliInfo:
			// <volume name> (optional for info)
			if( paramCount > paramIndex )
				m_CliVolumeName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		case cliRenameVolume:
			// <old volume name> <new volume name>
			if( paramCount > paramIndex )
				m_CliVolumeName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( paramCount > paramIndex )
				m_CliNewName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		case cliList:
		case cliExport:
			// optional volume name and folder path inside it
			if( paramCount > paramIndex )
				m_CliVolumeName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( paramCount > paramIndex )
				m_CliVolumePath = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( m_CliCommand == cliExport ) {
				wxString value;
				if( cmdParser.Found( wxT("virtual"), &value ) )
					m_CliVirtualPath = value;
				if( cmdParser.Found( wxT("output"), &value ) )
					m_CliOutputFile = value;
				if( cmdParser.Found( wxT("separator"), &value ) )
					m_CliSeparator = value;
				m_CliNoHeaders = cmdParser.Found( wxT("no-headers") );
			}
			break;
		case cliSearch:
			// <search text>; the scope comes from --volume and --path
			if( paramCount > paramIndex )
				m_CliSearchText = cmdParser.GetParam( paramIndex );
			paramIndex++;
			{
				wxString value;
				if( cmdParser.Found( wxT("volume"), &value ) )
					m_CliVolumeName = value;
				if( cmdParser.Found( wxT("path"), &value ) )
					m_CliVolumePath = value;
				if( cmdParser.Found( wxT("mode"), &value ) )
					m_CliSearchMode = value;
			}
			break;
		case cliBackup:
			// <backup file>
			if( paramCount > paramIndex )
				m_CliBackupFile = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		case cliRestore:
			// <backup file> <catalog to create>
			if( paramCount > paramIndex )
				m_CliBackupFile = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( paramCount > paramIndex )
				m_CliTargetFile = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		case cliConvert:
			// <catalog to convert in place>
			if( paramCount > paramIndex )
				m_CliTargetFile = cmdParser.GetParam( paramIndex );
			paramIndex++;
			break;
		default:
			break;
	}

	{
		wxString value;
		if( cmdParser.Found( wxT("format"), &value ) )
			m_CliFormat = value;
		if( cmdParser.Found( wxT("log"), &value ) )
			m_CliLogFile = value;
		// a shell line inherits the shell's quiet setting; --quiet only adds to it
		m_CliQuiet = m_CliQuiet || cmdParser.Found( wxT("quiet") );
	}

	if( paramCount > paramIndex ) {
		return _("Too many parameters on the command line");
	}

	if( !m_CliFormat.empty() && m_CliFormat != wxT("text")
		&& m_CliFormat != wxT("json") && m_CliFormat != wxT("csv") ) {
		return _("The --format option must be text, json or csv");
	}
	if( cmdParser.Found( wxT("format") )
		&& m_CliCommand != cliList && m_CliCommand != cliSearch && m_CliCommand != cliInfo ) {
		return _("The --format option is only valid with the list, search and info commands");
	}
	if( cmdParser.Found( wxT("plain") ) ) {
		if( m_CliCommand != cliList )
			return _("The --plain option is only valid with the list command");
		if( m_CliFormat == wxT("json") || m_CliFormat == wxT("csv") )
			return _("The --plain option cannot be used with --format json or csv");
	}

	// command options that make no sense for this command
	if( m_CliCommand != cliUpdateVolume && m_CliCommand != cliCatalogVolume && cmdParser.Found( wxT("no-audio") ) ) {
		return _("The --no-audio option is only valid with the update and catalog commands");
	}
	if( m_CliCommand != cliSearch
		&& ( cmdParser.Found( wxT("volume") ) || cmdParser.Found( wxT("path") ) || cmdParser.Found( wxT("mode") ) ) ) {
		return _("The --volume, --path and --mode options are only valid with the search command");
	}
	if( m_CliCommand != cliExport
		&& ( cmdParser.Found( wxT("output") ) || cmdParser.Found( wxT("separator") ) || cmdParser.Found( wxT("no-headers") ) ) ) {
		return _("The --output, --separator and --no-headers options are only valid with the export command");
	}
	if( m_CliCommand == cliExport && cmdParser.Found( wxT("separator") )
		&& m_CliSeparator != wxT(",") && m_CliSeparator != wxT("tab") && m_CliSeparator != wxT("|") ) {
		return _("The --separator option must be ',', 'tab' or '|'");
	}
	if( cmdParser.Found( wxT("virtual") ) && m_CliCommand != cliExport )
		return _("The --virtual option is only valid with the export command");
	if( m_CliCommand == cliExport && cmdParser.Found( wxT("virtual") ) && m_CliVirtualPath.empty() )
		return _("The --virtual option requires a virtual folder path");
	if( m_CliCommand == cliExport && !m_CliVirtualPath.empty() && ( !m_CliVolumeName.empty() || !m_CliVolumePath.empty() ) )
		return _("The --virtual option cannot be combined with a volume name or folder path");
	if( m_CliCommand == cliSearch && m_CliVolumeName.empty() && !m_CliVolumePath.empty() ) {
		return _("The --path option requires the --volume option");
	}
	if( !m_CliSearchMode.empty() && m_CliSearchMode != wxT("equal")
		&& m_CliSearchMode != wxT("starts-with") && m_CliSearchMode != wxT("contains") ) {
		return _("The --mode option must be equal, starts-with or contains");
	}
	if( m_CliCommand != cliCatalogVolume && cmdParser.Found( wxT("volume-name") ) ) {
		return _("The --volume-name option is only valid with the catalog command");
	}
	if( ( m_CliCommand != cliList || m_CliVolumeName.empty() )
		&& ( cmdParser.Found( wxT("recursive") ) || cmdParser.Found( wxT("folders") ) || cmdParser.Found( wxT("no-files") ) ) ) {
		return _("The --recursive, --folders and --no-files options are only valid when listing a volume");
	}

	bool missing = m_CatalogName.empty();
	if( m_CliCommand == cliRestore )
		missing = m_CliBackupFile.empty() || m_CliTargetFile.empty();
	else if( m_CliCommand == cliConvert )
		missing = m_CliTargetFile.empty();
	else if( m_CliCommand == cliUpdateVolume )
		missing = missing || m_CliVolumeName.empty() || m_CliVolumePath.empty();
	else if( m_CliCommand == cliCatalogVolume )
		missing = missing || m_CliVolumePath.empty();
	else if( m_CliCommand == cliRemoveVolume )
		missing = missing || m_CliVolumeName.empty();
	else if( m_CliCommand == cliRenameVolume )
		missing = missing || m_CliVolumeName.empty() || m_CliNewName.empty();
	else if( m_CliCommand == cliSearch )
		missing = missing || m_CliSearchText.empty();
	else if( m_CliCommand == cliBackup )
		missing = missing || m_CliBackupFile.empty();
	if( missing ) {
		return _("Not enough parameters on the command line");
	}
	return wxEmptyString;
}

// true when the standard input is a console (not a file or a pipe)
static bool StdinIsTerminal() {
#ifdef __WXMSW__
	return _isatty( _fileno( stdin ) ) != 0;
#else
	return isatty( fileno( stdin ) ) != 0;
#endif
}

// true when the standard output is a console; prompts and the interactive
// banner are written only when both ends are consoles, so redirecting stdout
// to a file or a pipe does not mix them into the captured output
static bool StdoutIsTerminal() {
#ifdef __WXMSW__
	return _isatty( _fileno( stdout ) ) != 0;
#else
	return isatty( fileno( stdout ) ) != 0;
#endif
}

// the commands available in the shell: the normal commands without the
// catalog, which is already open
static wxString ShellUsageText() {
	return _( "Commands (the catalog is already open):\n"
		"  cd        [volume name or folder]  changes the current folder (cd .. goes up)\n"
		"  ls, dir   [--plain]  lists the current folder with size and date;\n"
		"            --plain lists the names only\n"
		"  pwd       shows the current folder\n"
		"  update    <volume name> <volume path>\n"
		"  catalog   <volume path> [--volume-name <volume name>]\n"
		"  remove    <volume name>\n"
		"  rename    <old volume name> <new volume name>\n"
		"  info      [volume name]\n"
		"  list      [volume name] [path] [-r] [--folders] [--no-files] [--plain]\n"
		"  search    <text> [--volume <volume name>] [--path <folder>] [--mode <mode>]\n"
		"  export    [volume name] [path]\n"
		"  backup    <backup file>\n"
		"  compact\n"
		"  Tab completes commands, options, volumes and folders; Up/Down recall previous lines\n"
		"  exit or quit leaves the shell, -h shows this help" );
}

int CVvvApp::CliShell() {
	// the catalog stays open: each line runs a command against it
	const bool interactive = StdinIsTerminal() && StdoutIsTerminal();
	const wxString catalogName = m_CatalogName;
	m_ShellVolumeName = wxEmptyString;
	m_ShellFolderPath = wxEmptyString;
	m_ShellQuiet = m_CliQuiet;
	m_ShellLogFile = m_CliLogFile;
	if( interactive )
		CUtils::MsgStdout( wxString::Format( _("Interactive mode for %s: type exit to leave, -h for the commands."), catalogName ) );
	CShellLineEditor editor( [this]( const wxString& line ) { return ShellComplete( line ); } );
	int shellExitCode = 0;
	bool firstLine = true;
	while( true ) {
		wxString cmdLine;
		if( interactive ) {
			const wxString prompt = m_ShellVolumeName.empty() ? wxString( wxT("vvv> ") ) : ShellLocation() + wxT("> ");
			if( !editor.ReadLine( prompt, cmdLine ) )
				break;
		}
		else {
			std::string line;
			if( !std::getline( std::cin, line ) )
				break;	// end of input (ctrl-Z on Windows, ctrl-D elsewhere)
			// strip a UTF-8 byte order mark from the start of piped command files
			if( firstLine && line.size() >= 3
				&& (unsigned char) line[0] == 0xEF && (unsigned char) line[1] == 0xBB && (unsigned char) line[2] == 0xBF )
				line.erase( 0, 3 );
			firstLine = false;
			if( line.find( '\0' ) != std::string::npos ) {
				CUtils::MsgStderr( _("The shell input line contains an invalid NUL character") );
				shellExitCode = 1;
				continue;
			}
			cmdLine = CUtils::std2wx( line, &wxConvUTF8 );
		}
		cmdLine.Trim();
		cmdLine.Trim( false );
		if( cmdLine.empty() )
			continue;
		if( cmdLine == wxT("exit") || cmdLine == wxT("quit") )
			break;
		int lineExitCode = 0;
		const bool keepGoing = RunShellLine( catalogName, cmdLine, lineExitCode );
		if( lineExitCode != 0 )
			shellExitCode = lineExitCode;
		if( !keepGoing )
			break;
	}
	return shellExitCode;
}

bool CVvvApp::RunShellLine( const wxString& catalogName, const wxString& cmdLine, int& exitCode ) {
	exitCode = 0;
#ifdef __WXMSW__
	wxArrayString tokens = wxCmdLineParser::ConvertStringToArgs( cmdLine );
#else
	// POSIX quoting: '...', "..." and backslash escapes
	wxArrayString tokens = wxCmdLineParser::ConvertStringToArgs( cmdLine, wxCMD_LINE_SPLIT_UNIX );
#endif
	if( tokens.empty() )
		return true;

	// the browse built-ins (cd, ls, pwd) work on the current location
	if( RunShellBuiltin( tokens, exitCode ) )
		return true;

	// parse the line like the command line with the catalog already open:
	// insert the catalog name after the command, so the normal parser and
	// parameter mapping apply unchanged. argv[0] is the program name, which
	// the parser skips. The arguments are passed as wxStrings, so characters
	// outside the ANSI code page are not lost on Windows.
	wxArrayString fullArgs;
	fullArgs.push_back( wxT("vvv") );
	fullArgs.push_back( tokens[0] );
	fullArgs.push_back( catalogName );
	for( size_t i = 1; i < tokens.size(); i++ )
		fullArgs.push_back( tokens[i] );
	std::vector<const wxChar*> argPtrs;
	for( size_t i = 0; i < fullArgs.size(); i++ )
		argPtrs.push_back( fullArgs[i].wc_str() );
	wxCmdLineArgsArray parserArgs;
	parserArgs.Init( (int) argPtrs.size(), argPtrs.data() );

	// reset the values read by the previous line; the shell's own quiet and
	// log settings are the defaults for the line
	m_CliCommand = cliNoCommand;
	m_CatalogName = catalogName;
	m_CliVolumeName = wxEmptyString;
	m_CliNewName = wxEmptyString;
	m_CliVolumePath = wxEmptyString;
	m_CliSearchText = wxEmptyString;
	m_CliSearchMode = wxEmptyString;
	m_CliOutputFile = wxEmptyString;
	m_CliSeparator = wxEmptyString;
	m_CliNoHeaders = false;
	m_CliBackupFile = wxEmptyString;
	m_CliTargetFile = wxEmptyString;
	m_CliVirtualPath = wxEmptyString;
	m_CliFormat = wxEmptyString;
	m_CliLogFile = m_ShellLogFile;
	m_CliQuiet = m_ShellQuiet;
	m_CliNoAudio = false;
	m_CliRecursive = false;
	m_CliFolders = false;
	m_CliNoFiles = false;
	m_CliPlain = false;

	wxCmdLineParser cmdParser( g_cmdLineDesc, (int) argPtrs.size(), parserArgs );
	int res;
	{
		wxLogNull log;
		res = cmdParser.Parse( false );
	}
	if( res == -1 || cmdParser.Found( wxT("help") ) ) {
		if( cmdParser.GetParamCount() > 0 ) {
			const wxString cmdHelp = CommandHelp( CommandFromName( cmdParser.GetParam( 0 ) ) );
			if( !cmdHelp.empty() ) {
				CUtils::MsgStdout( cmdHelp + wxT("\n\n") + _("In the shell the catalog is already open: omit <catalog>.") );
				return true;
			}
		}
		CUtils::MsgStdout( ShellUsageText() );
		return true;
	}
	if( res > 0 ) {
		CUtils::MsgStderr( ShellUsageText() );
		exitCode = 1;
		return true;
	}
	if( cmdParser.Found( wxT("version") ) ) {
		CUtils::MsgStdout( CUtils::GetApplicationName() + wxT(" ") + CUtils::GetApplicationVersion() );
		return true;
	}

	// the first parameter is the command
	m_CliCommand = CommandFromName( cmdParser.GetParam( 0 ) );
	if( m_CliCommand == cliNoCommand ) {
		CUtils::MsgStderr( _("Unknown command: ") + cmdParser.GetParam( 0 ) );
		exitCode = 1;
		return true;
	}
	if( m_CliCommand == cliShell || m_CliCommand == cliRestore || m_CliCommand == cliConvert ) {
		CUtils::MsgStderr( _("This command is not available in the shell: ") + cmdParser.GetParam( 0 ) );
		exitCode = 1;
		return true;
	}

	wxString paramError = ReadCommandParameters( cmdParser, 2 );
	if( !paramError.empty() ) {
		CUtils::MsgStderr( paramError );
		exitCode = 1;
		return true;
	}

	exitCode = RunCliCommand();
	if( exitCode == 0 && m_CliCommand == cliRenameVolume && m_ShellVolumeName == m_CliVolumeName )
		m_ShellVolumeName = m_CliNewName;
	if( exitCode == 0 && m_CliCommand == cliRemoveVolume && m_ShellVolumeName == m_CliVolumeName ) {
		// the current volume is gone: go back to the volume list
		m_ShellVolumeName = wxEmptyString;
		m_ShellFolderPath = wxEmptyString;
	}
	if( m_CliCommand == cliCompact && CBaseDB::GetDatabase() == NULL ) {
		// compaction closed the catalog: the shell cannot continue
		return false;
	}
	return true;
}

wxString CVvvApp::ShellLocation() {
	if( m_ShellVolumeName.empty() )
		return wxT("/");
	wxString location = m_ShellVolumeName;
	if( !m_ShellFolderPath.empty() )
		location += wxFileName::GetPathSeparator() + m_ShellFolderPath;
	return location;
}

int CVvvApp::ShellList( bool plain ) {
	if( m_ShellVolumeName.empty() ) {
		// the volume list: the list command already prints it as a table
		// (names only with --plain)
		m_CliFormat = wxEmptyString;
		m_CliPlain = plain;
		m_CliVolumeName = wxEmptyString;
		return CliList();
	}
	CVolumes vol;
	vol.VolumeName = m_ShellVolumeName;
	const int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}
	CVolumes volume( volumeID );
	wxString fullPath = volume.PhysicalPath;
	const int64_t folderID = FindFolderID( volumeID, volume.PhysicalPath, m_ShellFolderPath, fullPath );
	if( folderID < 0 ) {
		CUtils::MsgStderr( _("The path was not found in the volume") );
		return 2;
	}

	// short names only: the prompt already shows the folder
	const wxString sep( wxFileName::GetPathSeparator() );
	std::vector<std::pair<int64_t, wxString> > subfolders;
	std::map<int64_t, wxDateTime> folderDates;
	std::vector<FileListEntry> fileEntries;
	ReadFolderEntries( volumeID, folderID, true, true, subfolders, folderDates, fileEntries );
	CCliListWriter out( wxEmptyString, plain, false );
	for( size_t i = 0; i < subfolders.size(); i++ ) {
		wxDateTime date;
		std::map<int64_t, wxDateTime>::const_iterator it = folderDates.find( subfolders[i].first );
		if( it != folderDates.end() )
			date = it->second;
		out.WriteEntry( subfolders[i].second + sep, subfolders[i].second + sep, true, 0, date );
	}
	for( size_t i = 0; i < fileEntries.size(); i++ )
		out.WriteEntry( fileEntries[i].name, fileEntries[i].name, false, fileEntries[i].size, fileEntries[i].date );
	return 0;
}

int CVvvApp::ShellChangeDir( const wxString& target ) {
	if( m_ShellVolumeName.empty() ) {
		// from the volume list: a volume name enters it, ".." stays
		if( target == wxT("..") || target == wxT(".") || target == wxT("/") || target == wxT("\\") )
			return 0;
		CVolumes vol;
		vol.VolumeName = target;
		if( vol.GetIDFromName() < 0 ) {
			CUtils::MsgStderr( _("Volume name not found") );
			return 2;
		}
		m_ShellVolumeName = target;
		m_ShellFolderPath = wxEmptyString;
		return 0;
	}

	if( target == wxT("/") || target == wxT("\\") ) {
		// the root of the volume
		m_ShellFolderPath = wxEmptyString;
		return 0;
	}
	if( target == wxT("..") ) {
		if( m_ShellFolderPath.empty() ) {
			// one level up from the volume root: the volume list
			m_ShellVolumeName = wxEmptyString;
			return 0;
		}
		const int sep = m_ShellFolderPath.Find( wxFileName::GetPathSeparator(), true );
		m_ShellFolderPath = sep < 0 ? wxString() : m_ShellFolderPath.Left( sep );
		return 0;
	}

	CVolumes vol;
	vol.VolumeName = m_ShellVolumeName;
	const int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}
	CVolumes volume( volumeID );

	// the target is relative to the current folder
	wxString candidate = target;
	if( !m_ShellFolderPath.empty() && !wxIsAbsolutePath( target ) )
		candidate = m_ShellFolderPath + wxFileName::GetPathSeparator() + target;
	wxString fullPath = volume.PhysicalPath;
	if( FindFolderID( volumeID, volume.PhysicalPath, candidate, fullPath ) < 0 ) {
		// a plain name that is not a folder of this volume can be another
		// volume: like at the volume list, cd <volume name> switches to it
		if( !wxIsAbsolutePath( target ) && target != wxT(".")
			&& target.Find( wxFileName::GetPathSeparator() ) == wxNOT_FOUND && target.Find( wxT("/") ) == wxNOT_FOUND ) {
			CVolumes other;
			other.VolumeName = target;
			if( other.GetIDFromName() >= 0 ) {
				m_ShellVolumeName = target;
				m_ShellFolderPath = wxEmptyString;
				return 0;
			}
		}
		CUtils::MsgStderr( _("The path was not found in the volume") );
		return 2;
	}
	m_ShellFolderPath = fullPath.Mid( volume.PhysicalPath.length() );
	while( m_ShellFolderPath.StartsWith( wxFileName::GetPathSeparator() ) )
		m_ShellFolderPath = m_ShellFolderPath.Mid( 1 );
	return 0;
}

bool CVvvApp::RunShellBuiltin( const wxArrayString& tokens, int& exitCode ) {
	const wxString name = tokens[0];
	if( name != wxT("cd") && name != wxT("ls") && name != wxT("dir") && name != wxT("pwd") )
		return false;

	if( name == wxT("pwd") ) {
		if( tokens.size() > 1 ) {
			CUtils::MsgStderr( _("Usage: pwd") );
			exitCode = 1;
		}
		else
			CUtils::MsgStdout( ShellLocation() );
	}
	else if( name == wxT("ls") || name == wxT("dir") ) {
		bool plain = false;
		if( tokens.size() > 2 ) {
			CUtils::MsgStderr( _("Usage: ls|dir [--plain]") );
			exitCode = 1;
			return true;
		}
		if( tokens.size() == 2 ) {
			if( tokens[1] == wxT("--plain") || tokens[1] == wxT("-p") )
				plain = true;
			else {
				CUtils::MsgStderr( _("Usage: ls|dir [--plain]") );
				exitCode = 1;
				return true;
			}
		}
		exitCode = ShellList( plain );
	}
	else if( tokens.size() == 1 )
		CUtils::MsgStdout( ShellLocation() );	// like cmd: cd alone shows the location
	else if( tokens.size() > 2 ) {
		CUtils::MsgStderr( _("Too many parameters for cd") );
		exitCode = 1;
	}
	else
		exitCode = ShellChangeDir( tokens[1] );
	return true;
}

// one token of a shell line being completed; start is the position in the
// original line so quotes and spacing before the token are kept
struct ShellCompletionWord {
	wxString raw;
	wxString value;
	size_t start;
	size_t end;
	bool quoted;
};

static bool ShellIsSpace( wxUniChar c ) {
	return c == ' ' || c == '\t';
}

// splits a shell line for completion, keeping the original text of each token
// and accepting an unclosed quote while the user is still typing it;
// endsWithSpace tells whether the line ends in an unquoted, unescaped
// whitespace separator (not a quoted or backslash-escaped space)
static std::vector<ShellCompletionWord> SplitShellCompletionWords( const wxString& line, bool& endsWithSpace ) {
	std::vector<ShellCompletionWord> words;
	endsWithSpace = false;
	size_t i = 0;
	const size_t n = line.length();
	while( i < n ) {
		while( i < n && ShellIsSpace( line[i] ) )
			i++;
		if( i >= n )
			break;
		const size_t start = i;
		wxString value;
		bool quoted = false;
		wxUniChar quote = 0;
		while( i < n ) {
			const wxUniChar c = line[i];
#ifndef __WXMSW__
			// on POSIX a backslash escapes the next character, inside or
			// outside quotes, like wxCMD_LINE_SPLIT_UNIX used to split the line
			if( c == '\\' ) {
				if( i + 1 < n ) {
					value += line[i + 1];
					i += 2;
				}
				else
					i++;
				continue;
			}
#endif
			if( quote != 0 ) {
				if( c == quote ) {
					quote = 0;
					i++;
				}
				else {
					value += c;
					i++;
				}
			}
			else if( c == '"' || c == '\'' ) {
				quote = c;
				quoted = true;
				i++;
			}
			else if( ShellIsSpace( c ) )
				break;
			else {
				value += c;
				i++;
			}
		}
		words.push_back( ShellCompletionWord{ line.Mid( start, i - start ), value, start, i, quoted } );
		// true only if the last token is followed by a separator
		endsWithSpace = ( i < n && ShellIsSpace( line[i] ) );
	}
	return words;
}

static bool ShellStartsWith( const wxString& value, const wxString& prefix ) {
	if( prefix.empty() )
		return true;
	if( prefix.length() > value.length() )
		return false;
	return value.Left( prefix.length() ).IsSameAs( prefix, wxFileName::IsCaseSensitive() );
}

static wxString QuoteShellCompletionWord( const wxString& value, bool forceQuote ) {
	bool needQuote = forceQuote || value.Find( wxT(' ') ) != wxNOT_FOUND
		|| value.Find( wxT('\t') ) != wxNOT_FOUND
		|| value.Find( wxT('"') ) != wxNOT_FOUND
		|| value.Find( wxT('\'') ) != wxNOT_FOUND;
#ifndef __WXMSW__
	// backslash is an escape character in the POSIX shell line parser
	if( value.Find( wxT('\\') ) != wxNOT_FOUND )
		needQuote = true;
#endif
	if( !needQuote )
		return value;
	wxString quoted = value;
#ifndef __WXMSW__
	quoted.Replace( wxT("\\"), wxT("\\\\") );
#endif
	quoted.Replace( wxT("\""), wxT("\\\"") );
	return wxT("\"") + quoted + wxT("\"");
}

static wxString MakeShellCompletionLine( const wxString& line, bool endsWithSpace, size_t tokenStart,
	bool tokenQuoted, const wxString& value, bool trailingSpace ) {
	wxString result = endsWithSpace ? line : line.Left( tokenStart );
	result += QuoteShellCompletionWord( value, tokenQuoted );
	if( trailingSpace )
		result += wxT(" ");
	return result;
}

static void ShellListVolumeNames( wxArrayString& names ) {
	CVolumes vol;
	vol.DBStartQueryListVolumes();
	while( !vol.IsEOF() ) {
		names.Add( vol.VolumeName );
		vol.DBNextRow();
	}
}

static bool ShellFindVolumeID( const wxString& name, int64_t& volumeID ) {
	CVolumes vol;
	vol.VolumeName = name;
	const int64_t id = vol.GetIDFromName();
	if( id < 0 )
		return false;
	volumeID = id;
	return true;
}

// completes folder names for typed, a path relative to baseFolder inside the
// volume; directory and file names keep the separator typed so far
static wxArrayString ShellCompleteFolderPaths( int64_t volumeID, const wxString& baseFolder, const wxString& typed ) {
	const wxString nativeSep( wxFileName::GetPathSeparator() );
	int lastSep = -1;
	for( int i = (int) typed.length() - 1; i >= 0; i-- ) {
		const wxUniChar c = typed[i];
		if( c == '/' || c == '\\' ) {
			lastSep = i;
			break;
		}
	}
	const wxString dirPart = lastSep >= 0 ? typed.Left( lastSep + 1 ) : wxString();
	const wxString leaf = lastSep >= 0 ? typed.Mid( lastSep + 1 ) : typed;
	const bool rootRelative = !typed.empty() && ( typed[0] == '/' || typed[0] == '\\' );

	wxString folderPath;
	if( !rootRelative && !baseFolder.empty() ) {
		folderPath = baseFolder;
		if( !dirPart.empty() ) {
			if( !folderPath.EndsWith( nativeSep ) && !folderPath.EndsWith( wxT("/") ) && !folderPath.EndsWith( wxT("\\") ) )
				folderPath += nativeSep;
			folderPath += dirPart;
		}
	}
	else
		folderPath = dirPart;

	CVolumes volume( volumeID );
	wxString fullPath;
	const int64_t folderID = FindFolderID( volumeID, volume.PhysicalPath, folderPath, fullPath );
	if( folderID < 0 )
		return wxArrayString();
	std::vector<std::pair<int64_t, wxString> > subfolders;
	ReadSubfolders( volumeID, folderID, subfolders );
	wxArrayString values;
	for( size_t i = 0; i < subfolders.size(); i++ ) {
		if( ShellStartsWith( subfolders[i].second, leaf ) )
			values.Add( dirPart + subfolders[i].second );
	}
	return values;
}

// completes local file or directory names for the commands that take paths
// on this computer; directoriesOnly is used for catalog and update
static wxArrayString ShellCompleteLocalPaths( const wxString& typed, bool directoriesOnly ) {
	int lastSep = -1;
	for( int i = (int) typed.length() - 1; i >= 0; i-- ) {
		const wxUniChar c = typed[i];
		if( c == '/' || c == '\\' ) {
			lastSep = i;
			break;
		}
	}
	const wxString dirPart = lastSep >= 0 ? typed.Left( lastSep + 1 ) : wxString();
	const wxString leaf = lastSep >= 0 ? typed.Mid( lastSep + 1 ) : typed;
	const wxString dirToList = dirPart.empty() ? wxString( wxT(".") ) : dirPart;
	wxArrayString values;
	if( !wxDirExists( dirToList ) )
		return values;
	wxDir dir( dirToList );
	if( !dir.IsOpened() )
		return values;
	wxString name;
	const int flags = directoriesOnly ? wxDIR_DIRS : ( wxDIR_DIRS | wxDIR_FILES );
	bool more = dir.GetFirst( &name, wxEmptyString, flags );
	while( more ) {
		if( ShellStartsWith( name, leaf ) ) {
			if( !directoriesOnly || wxDirExists( JoinPath( dirToList, name ) ) )
				values.Add( dirPart + name );
		}
		more = dir.GetNext( &name );
	}
	return values;
}

static wxArrayString ShellCommandOptions( const wxString& command ) {
	wxArrayString options;
	if( command == wxT("ls") || command == wxT("dir") ) {
		options.Add( wxT("--plain") );
		options.Add( wxT("-p") );
		return options;
	}
	const bool takesCommon = command == wxT("update") || command == wxT("catalog")
		|| command == wxT("remove") || command == wxT("rename") || command == wxT("info")
		|| command == wxT("list") || command == wxT("search") || command == wxT("export")
		|| command == wxT("backup") || command == wxT("compact");
	if( command == wxT("catalog") ) {
		options.Add( wxT("--volume-name") );
		options.Add( wxT("--no-audio") );
	}
	else if( command == wxT("update") )
		options.Add( wxT("--no-audio") );
	else if( command == wxT("info") )
		options.Add( wxT("--format") );
	else if( command == wxT("list") ) {
		options.Add( wxT("-r") );
		options.Add( wxT("--recursive") );
		options.Add( wxT("--folders") );
		options.Add( wxT("--no-files") );
		options.Add( wxT("--plain") );
		options.Add( wxT("--format") );
	}
	else if( command == wxT("search") ) {
		options.Add( wxT("--volume") );
		options.Add( wxT("--path") );
		options.Add( wxT("--mode") );
		options.Add( wxT("--format") );
	}
	else if( command == wxT("export") ) {
		options.Add( wxT("--virtual") );
		options.Add( wxT("--output") );
		options.Add( wxT("--separator") );
		options.Add( wxT("--no-headers") );
	}
	if( takesCommon ) {
		options.Add( wxT("--log") );
		options.Add( wxT("-q") );
		options.Add( wxT("--quiet") );
		options.Add( wxT("-h") );
		options.Add( wxT("--help") );
	}
	return options;
}

static bool ShellOptionTakesValue( const wxString& option ) {
	return option == wxT("--format") || option == wxT("--log") || option == wxT("--volume")
		|| option == wxT("--path") || option == wxT("--mode") || option == wxT("--output")
		|| option == wxT("--separator") || option == wxT("--volume-name") || option == wxT("--virtual")
		|| option == wxT("-s") || option == wxT("--settings")
		|| option == wxT("-d") || option == wxT("--data-folder");
}

wxArrayString CVvvApp::ShellComplete( const wxString& line ) {
	wxArrayString candidates;
	bool endsWithSpace = false;
	const std::vector<ShellCompletionWord> words = SplitShellCompletionWords( line, endsWithSpace );
	const size_t currentIndex = endsWithSpace ? words.size()
		: ( words.empty() ? 0 : words.size() - 1 );
	wxString currentValue;
	size_t currentStart = line.length();
	bool currentQuoted = false;
	if( !endsWithSpace && !words.empty() ) {
		currentValue = words.back().value;
		currentStart = words.back().start;
		currentQuoted = words.back().quoted;
	}

	// adds a candidate only when it matches what has been typed; the line
	// built here is the complete replacement for the current input
	auto addCandidate = [&]( const wxString& value, bool trailingSpace ) {
		if( !ShellStartsWith( value, currentValue ) )
			return;
		candidates.Add( MakeShellCompletionLine( line, endsWithSpace, currentStart,
			currentQuoted, value, trailingSpace ) );
	};

	if( currentIndex == 0 ) {
		static const wxChar* const commands[] = {
			wxT("cd"), wxT("dir"), wxT("ls"), wxT("pwd"), wxT("update"), wxT("catalog"),
			wxT("remove"), wxT("rename"), wxT("info"), wxT("list"), wxT("search"),
			wxT("export"), wxT("backup"), wxT("compact"), wxT("exit"), wxT("quit")
		};
		for( size_t i = 0; i < sizeof( commands ) / sizeof( commands[0] ); i++ )
			addCandidate( commands[i], true );
		if( currentValue.StartsWith( wxT("-") ) ) {
			addCandidate( wxT("-h"), true );
			addCandidate( wxT("--help"), true );
		}
		return candidates;
	}

	const wxString command = words[0].value;

	// the previous token is an option that needs a value
	if( words[currentIndex - 1].value.StartsWith( wxT("-") )
		&& ShellOptionTakesValue( words[currentIndex - 1].value ) ) {
		const wxString option = words[currentIndex - 1].value;
		wxArrayString values;
		if( option == wxT("--format") ) {
			values.Add( wxT("text") );
			values.Add( wxT("json") );
			values.Add( wxT("csv") );
		}
		else if( option == wxT("--mode") ) {
			values.Add( wxT("equal") );
			values.Add( wxT("starts-with") );
			values.Add( wxT("contains") );
		}
		else if( option == wxT("--separator") ) {
			values.Add( wxT(",") );
			values.Add( wxT("tab") );
			values.Add( wxT("|") );
		}
		else if( option == wxT("--volume") )
			ShellListVolumeNames( values );
		else if( option == wxT("--path") ) {
			wxString volumeName;
			for( size_t i = 1; i + 1 < currentIndex; i++ ) {
				if( words[i].value == wxT("--volume") )
					volumeName = words[i + 1].value;
			}
			int64_t volumeID = -1;
			if( !volumeName.empty() && ShellFindVolumeID( volumeName, volumeID ) )
				values = ShellCompleteFolderPaths( volumeID, wxEmptyString, currentValue );
		}
		else if( option == wxT("--log") || option == wxT("--output") )
			values = ShellCompleteLocalPaths( currentValue, false );
		for( size_t i = 0; i < values.GetCount(); i++ )
			addCandidate( values[i], true );
		return candidates;
	}

	// an option being typed: offer the options valid for this command; cd has
	// no options, so a folder name starting with '-' is still completed there
	if( currentValue.StartsWith( wxT("-") ) ) {
		const wxArrayString options = ShellCommandOptions( command );
		if( !options.IsEmpty() ) {
			for( size_t i = 0; i < options.GetCount(); i++ )
				addCandidate( options[i], true );
			return candidates;
		}
	}

	// count the positional parameters already typed (options and their values
	// are skipped) to know which parameter is being completed
	wxArrayString positionals;
	bool endOfOptions = false;
	for( size_t i = 1; i < currentIndex; i++ ) {
		const wxString value = words[i].value;
		if( !endOfOptions && value == wxT("--") ) {
			endOfOptions = true;
			continue;
		}
		if( !endOfOptions && value.StartsWith( wxT("-") ) ) {
			if( ShellOptionTakesValue( value ) && i + 1 < currentIndex )
				i++;
			continue;
		}
		positionals.Add( value );
	}

	if( command == wxT("cd") ) {
		if( !positionals.IsEmpty() )
			return candidates;
		int64_t volumeID = -1;
		if( m_ShellVolumeName.empty() || !ShellFindVolumeID( m_ShellVolumeName, volumeID ) ) {
			wxArrayString volumes;
			ShellListVolumeNames( volumes );
			for( size_t i = 0; i < volumes.GetCount(); i++ )
				addCandidate( volumes[i], true );
			return candidates;
		}
		wxArrayString values;
		const bool hasSeparator = currentValue.Find( wxT('\\') ) != wxNOT_FOUND
			|| currentValue.Find( wxT('/') ) != wxNOT_FOUND;
		if( hasSeparator )
			values = ShellCompleteFolderPaths( volumeID, m_ShellFolderPath, currentValue );
		else {
			values = ShellCompleteFolderPaths( volumeID, m_ShellFolderPath, currentValue );
			if( ShellStartsWith( wxT(".."), currentValue ) )
				values.Add( wxT("..") );
			// a plain name can also be another volume: cd switches to it
			ShellListVolumeNames( values );
		}
		for( size_t i = 0; i < values.GetCount(); i++ )
			addCandidate( values[i], true );
		return candidates;
	}

	if( command == wxT("list") ) {
		if( positionals.IsEmpty() ) {
			wxArrayString volumes;
			ShellListVolumeNames( volumes );
			for( size_t i = 0; i < volumes.GetCount(); i++ )
				addCandidate( volumes[i], true );
		}
		else if( positionals.GetCount() == 1 ) {
			int64_t volumeID = -1;
			if( ShellFindVolumeID( positionals[0], volumeID ) ) {
				const wxArrayString values = ShellCompleteFolderPaths( volumeID, wxEmptyString, currentValue );
				for( size_t i = 0; i < values.GetCount(); i++ )
					addCandidate( values[i], true );
			}
		}
		return candidates;
	}

	if( command == wxT("info") || command == wxT("remove") || command == wxT("rename")
		|| command == wxT("update") || command == wxT("export") ) {
		if( positionals.IsEmpty() ) {
			wxArrayString volumes;
			ShellListVolumeNames( volumes );
			for( size_t i = 0; i < volumes.GetCount(); i++ )
				addCandidate( volumes[i], true );
		}
		else if( positionals.GetCount() == 1 && command == wxT("export") ) {
			int64_t volumeID = -1;
			if( ShellFindVolumeID( positionals[0], volumeID ) ) {
				const wxArrayString values = ShellCompleteFolderPaths( volumeID, wxEmptyString, currentValue );
				for( size_t i = 0; i < values.GetCount(); i++ )
					addCandidate( values[i], true );
			}
		}
		else if( positionals.GetCount() == 1 && command == wxT("update") ) {
			const wxArrayString values = ShellCompleteLocalPaths( currentValue, true );
			for( size_t i = 0; i < values.GetCount(); i++ )
				addCandidate( values[i], true );
		}
		return candidates;
	}

	if( command == wxT("catalog") && positionals.IsEmpty() ) {
		const wxArrayString values = ShellCompleteLocalPaths( currentValue, true );
		for( size_t i = 0; i < values.GetCount(); i++ )
			addCandidate( values[i], true );
	}
	else if( command == wxT("backup") && positionals.IsEmpty() ) {
		const wxArrayString values = ShellCompleteLocalPaths( currentValue, false );
		for( size_t i = 0; i < values.GetCount(); i++ )
			addCandidate( values[i], true );
	}
	return candidates;
}

int CVvvApp::CliUpdateVolume() {
	// the path is stored in the catalog: make it absolute, so it does not
	// depend on the directory this command is run from
	const wxString volumePath = NormalizeVolumePath( m_CliVolumePath );
	if( !wxDirExists( volumePath ) ) {
		CUtils::MsgStderr( _("The volume path does not exist") );
		return 2;
	}

	// The catalog has already been opened (and, if needed, upgraded) by
	// ExecuteCliCommand. Just look up the volume and update it.
	CVolumes vol;
	vol.VolumeName = m_CliVolumeName;
	int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}

	CCatalogVolumeFunctions cvf( NULL, !m_CliNoAudio );
	cvf.UpdateVolume( volumePath, volumeID );

	PrintScanCounts( wxString::Format( _("Volume \"%s\" updated"), m_CliVolumeName ),
		cvf.GetAddedFiles(), cvf.GetUpdatedFiles(), cvf.GetDeletedFiles(), cvf.GetDeletedFolders(), cvf.GetUnchangedFiles() );
	return 0;
}

int CVvvApp::CliCatalogVolume() {
	// the path is stored in the catalog: make it absolute, so it does not
	// depend on the directory this command is run from
	const wxString volumePath = NormalizeVolumePath( m_CliVolumePath );
	if( !wxDirExists( volumePath ) ) {
		CUtils::MsgStderr( _("The volume path does not exist") );
		return 2;
	}

	wxString volumeName = m_CliVolumeName;
	if( volumeName.empty() )
		volumeName = DefaultVolumeName( volumePath );

	CCatalogVolumeFunctions cvf( NULL, !m_CliNoAudio );
	int64_t volumeID;
	try {
		volumeID = cvf.CatalogVolume( volumePath, volumeName );
	}
	catch( CDataErrorException& e ) {
		if( e.GetErrorCause() == CDataErrorException::ecUnique ) {
			CUtils::MsgStderr( _("This volume name is already present in the database") );
			return 2;
		}
		throw;
	}

	PrintScanCounts( wxString::Format( _("Volume \"%s\" cataloged (ID %s)"), volumeName, CUtils::long2string( volumeID ) ),
		cvf.GetAddedFiles(), cvf.GetUpdatedFiles(), cvf.GetDeletedFiles(), cvf.GetDeletedFolders(), cvf.GetUnchangedFiles() );
	return 0;
}

int CVvvApp::CliRemoveVolume() {
	CVolumes vol;
	vol.VolumeName = m_CliVolumeName;
	const int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}

	// deletes the volume record and its paths/files from the catalog; the
	// files on disk are not touched
	CVolumes toDelete;
	toDelete.VolumeID = volumeID;
	try {
		toDelete.DbDelete();
	}
	catch( CDataErrorException& e ) {
		if( e.GetErrorCause() == CDataErrorException::ecReferentialIntegrity ) {
			CUtils::MsgStderr( _("Unable to delete this volume: at least one of its files is used in the virtual view") );
			return 2;
		}
		throw;
	}
	CBaseDB::GetDatabase()->UpdateStatistics( CBaseDB::usAll );

	if( !m_CliQuiet )
		CUtils::MsgStdout( wxString::Format( _("Volume \"%s\" removed"), m_CliVolumeName ) );
	return 0;
}

int CVvvApp::CliRenameVolume() {
	CVolumes vol;
	vol.VolumeName = m_CliVolumeName;
	const int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}

	CVolumes rename( volumeID );	// loads the current data
	const wxString oldName = rename.VolumeName;
	rename.VolumeName = m_CliNewName;
	try {
		rename.DbUpdate();
	}
	catch( CDataErrorException& e ) {
		if( e.GetErrorCause() == CDataErrorException::ecUnique ) {
			CUtils::MsgStderr( _("The new volume name is already present in the database") );
			return 2;
		}
		throw;
	}

	if( !m_CliQuiet )
		CUtils::MsgStdout( wxString::Format( _("Volume \"%s\" renamed to \"%s\""), oldName, m_CliNewName ) );
	return 0;
}

// prints "label: value" lines with the values aligned
static void PrintInfoLines( const std::vector<std::pair<wxString, wxString> >& lines ) {
	size_t width = 0;
	for( size_t i = 0; i < lines.size(); i++ ) {
		if( lines[i].first.length() > width )
			width = lines[i].first.length();
	}
	for( size_t i = 0; i < lines.size(); i++ )
		CUtils::MsgStdout( PadRight( lines[i].first + wxT(":"), width + 1 ) + wxT(" ") + lines[i].second );
}

int CVvvApp::CliInfo() {
	// key: the stable english name used by the machine formats
	// label: the translated name shown by the text format
	// value: the text format value; machine: the json/csv value (numeric
	// fields are written as numbers)
	struct InfoLine {
		wxString key;
		wxString label;
		wxString value;
		CCliValue machine;
	};
	std::vector<InfoLine> lines;
	if( m_CliVolumeName.empty() ) {
		// catalog information
		CBaseDB* db = CBaseDB::GetDatabase();
		long volumeCount = 0;
		CVolumes vol;
		vol.DBStartQueryListVolumes();
		while( !vol.IsEOF() ) {
			volumeCount++;
			vol.DBNextRow();
		}
		const int dbVersion = db->GetDatabaseVersion();
		const int expectedVersion = CUtils::GetExpectedDatabaseVersion();
		lines.push_back( InfoLine{ wxT("catalog"), _("Catalog"), db->GetDatabaseName(), CCliValue::Text( db->GetDatabaseName() ) } );
		lines.push_back( InfoLine{ wxT("databaseVersion"), _("Database version"),
			CUtils::long2string( dbVersion ) + wxT(" (") + _("expected") + wxT(": ") + CUtils::long2string( expectedVersion ) + wxT(")"),
			CCliValue::Number( CUtils::long2string( dbVersion ) ) } );
		lines.push_back( InfoLine{ wxT("volumes"), _("Volumes"), CUtils::long2string( volumeCount ), CCliValue::Number( CUtils::long2string( volumeCount ) ) } );
	}
	else {
		// information about one volume
		CVolumes vol;
		vol.VolumeName = m_CliVolumeName;
		const int64_t volumeID = vol.GetIDFromName();
		if( volumeID < 0 ) {
			CUtils::MsgStderr( _("Volume name not found") );
			return 2;
		}
		CVolumes volume( volumeID );
		lines.push_back( InfoLine{ wxT("id"), _("ID"), CUtils::long2string( volumeID ), CCliValue::Number( CUtils::long2string( volumeID ) ) } );
		lines.push_back( InfoLine{ wxT("name"), _("Name"), volume.VolumeName, CCliValue::Text( volume.VolumeName ) } );
		lines.push_back( InfoLine{ wxT("path"), _("Path"), volume.PhysicalPath, CCliValue::Text( volume.PhysicalPath ) } );
		lines.push_back( InfoLine{ wxT("description"), _("Description"), volume.VolumeDescription, CCliValue::Text( volume.VolumeDescription ) } );
		const wxString cataloged = volume.CatalogDate.IsValid() ? volume.CatalogDate.FormatISOCombined( ' ' ) : wxString( wxT("-") );
		const wxString lastUpdate = volume.LastUpdateDate.IsValid() ? volume.LastUpdateDate.FormatISOCombined( ' ' ) : wxString( wxT("-") );
		lines.push_back( InfoLine{ wxT("cataloged"), _("Cataloged"), cataloged, CCliValue::Text( cataloged ) } );
		lines.push_back( InfoLine{ wxT("lastUpdate"), _("Last update"), lastUpdate, CCliValue::Text( lastUpdate ) } );
		if( volume.HasSpaceInfo() ) {
			// the machine formats get the exact byte counts, not the human
			// readable text whose separators depend on the locale
			lines.push_back( InfoLine{ wxT("totalSpaceBytes"), _("Total space"), CUtils::HumanReadableFileSize( volume.TotalSpace ), CCliValue::Number( volume.TotalSpace.ToString() ) } );
			lines.push_back( InfoLine{ wxT("freeSpaceBytes"), _("Free space"), CUtils::HumanReadableFileSize( volume.FreeSpace ), CCliValue::Number( volume.FreeSpace.ToString() ) } );
		}
	}

	if( m_CliFormat == wxT("json") || m_CliFormat == wxT("csv") ) {
		std::vector<std::pair<wxString, CCliValue> > rows;
		for( size_t i = 0; i < lines.size(); i++ )
			rows.push_back( std::make_pair( lines[i].key, lines[i].machine ) );
		PrintNameValueRows( m_CliFormat, rows );
	}
	else {
		std::vector<std::pair<wxString, wxString> > textLines;
		for( size_t i = 0; i < lines.size(); i++ )
			textLines.push_back( std::make_pair( lines[i].label, lines[i].value ) );
		PrintInfoLines( textLines );
	}
	return 0;
}

int CVvvApp::CliList() {
	if( !m_CliVolumeName.empty() ) {
		// list the content of a folder of one volume: detailed columns by
		// default, full paths only with --plain, or JSON/CSV rows
		CVolumes vol;
		vol.VolumeName = m_CliVolumeName;
		const int64_t volumeID = vol.GetIDFromName();
		if( volumeID < 0 ) {
			CUtils::MsgStderr( _("Volume name not found") );
			return 2;
		}
		CVolumes volume( volumeID );

		// the path names stored below the volume are relative to its
		// physical path; an empty folder path means the volume root
		wxString folderPath = volume.PhysicalPath;
		const int64_t folderID = FindFolderID( volumeID, volume.PhysicalPath, m_CliVolumePath, folderPath );
		if( folderID < 0 ) {
			CUtils::MsgStderr( _("The path was not found in the volume") );
			return 2;
		}
		// --no-files implies --folders: without files only folders are left
		CCliListWriter writer( m_CliFormat, m_CliPlain, true );
		ListFolderContent( volumeID, folderID, folderPath, m_CliRecursive, m_CliFolders || m_CliNoFiles, !m_CliNoFiles, writer );
		return 0;
	}

	// list the volumes as an aligned table, or as CSV/JSON rows
	std::vector<std::vector<wxString> > rows;
	const wxString idHeader = wxT("ID");
	const wxString nameHeader = _("Name");
	const wxString pathHeader = _("Path");
	const wxString dateHeader = _("Last change");
	size_t idWidth = idHeader.length();
	size_t nameWidth = nameHeader.length();
	size_t pathWidth = pathHeader.length();
	CVolumes vol;
	vol.DBStartQueryListVolumes();
	while( !vol.IsEOF() ) {
		std::vector<wxString> row;
		row.push_back( CUtils::long2string( (int64_t) vol.VolumeID ) );
		row.push_back( vol.VolumeName );
		row.push_back( vol.PhysicalPath );
		// the update date is set by a scan: a volume that was only cataloged
		// shows its catalog date instead
		wxDateTime lastChange = vol.LastUpdateDate;
		if( !lastChange.IsValid() )
			lastChange = vol.CatalogDate;
		row.push_back( lastChange.IsValid() ? lastChange.FormatISOCombined( ' ' ) : wxString( wxT("-") ) );
		if( row[0].length() > idWidth )
			idWidth = row[0].length();
		if( row[1].length() > nameWidth )
			nameWidth = row[1].length();
		if( row[2].length() > pathWidth )
			pathWidth = row[2].length();
		rows.push_back( row );
		vol.DBNextRow();
	}

	if( m_CliFormat == wxT("json") || m_CliFormat == wxT("csv") ) {
		std::vector<wxString> keys;
		keys.push_back( wxT("id") );
		keys.push_back( wxT("name") );
		keys.push_back( wxT("path") );
		keys.push_back( wxT("lastChange") );
		CCliRowWriter writer( m_CliFormat, keys );
		for( size_t i = 0; i < rows.size(); i++ ) {
			std::vector<CCliValue> values;
			values.push_back( CCliValue::Number( rows[i][0] ) );
			values.push_back( CCliValue::Text( rows[i][1] ) );
			values.push_back( CCliValue::Text( rows[i][2] ) );
			values.push_back( CCliValue::Text( rows[i][3] ) );
			writer.WriteRow( values );
		}
	}
	else if( m_CliPlain ) {
		for( size_t i = 0; i < rows.size(); i++ )
			CUtils::MsgStdout( rows[i][1] );
	}
	else {
		CUtils::MsgStdout( PadLeft( idHeader, idWidth ) + wxT("  ") + PadRight( nameHeader, nameWidth )
			+ wxT("  ") + PadRight( pathHeader, pathWidth ) + wxT("  ") + dateHeader );
		for( size_t i = 0; i < rows.size(); i++ ) {
			CUtils::MsgStdout( PadLeft( rows[i][0], idWidth ) + wxT("  ")
				+ PadRight( rows[i][1], nameWidth ) + wxT("  ")
				+ PadRight( rows[i][2], pathWidth ) + wxT("  ") + rows[i][3] );
		}
	}
	return 0;
}

int CVvvApp::CliSearch() {
	// the same search syntax as the GUI search box: words, +required,
	// -excluded and "quoted sentences"
	wxString searchText = m_CliSearchText;
	searchText.MakeUpper();
	CDecodeSearchString ds( searchText );
	if( !ds.DecodeString() ) {
		CUtils::MsgStderr( _("Incorrect search data") );
		return 1;
	}
	// the same three modes as the GUI radio box, contains by default
	FilenameSearchKind searchKind = fskContains;
	if( m_CliSearchMode == wxT("equal") )
		searchKind = fskIsEqual;
	else if( m_CliSearchMode == wxT("starts-with") )
		searchKind = fskStartsWith;
	wxString wh = ds.CreateWhereClause( wxT("FILE_NAME"), searchKind );
	if( wh.empty() ) {
		// a text made only of spaces or quotes decodes to no condition
		CUtils::MsgStderr( _("Please enter some search data") );
		return 1;
	}

	// optional scope: a volume, or a folder inside it
	int64_t volumeID = 0;
	wxString folderPath;
	if( !m_CliVolumeName.empty() ) {
		CVolumes vol;
		vol.VolumeName = m_CliVolumeName;
		volumeID = vol.GetIDFromName();
		if( volumeID < 0 ) {
			CUtils::MsgStderr( _("Volume name not found") );
			return 2;
		}
		CVolumes volume( volumeID );
		folderPath = volume.PhysicalPath;
	}
	if( !m_CliVolumePath.empty() ) {
		// the same path argument as the list command
		const int64_t folderID = FindFolderID( volumeID, folderPath, m_CliVolumePath, folderPath );
		if( folderID < 0 ) {
			CUtils::MsgStderr( _("The path was not found in the volume") );
			return 2;
		}
	}

	// the folder data used to rebuild the physical path of each result
	std::map<int64_t, FolderInfo> folders;
	{
		CPaths path;
		path.DBStartMultiRowQuery( wxT("SELECT * FROM PATHS"), true );
		while( !path.IsEOF() ) {
			FolderInfo info;
			info.fatherID = path.FatherID.IsNull() ? 0 : (int64_t) path.FatherID;
			info.volumeID = path.VolumeID.IsNull() ? 0 : (int64_t) path.VolumeID;
			info.name = path.PathName;
			folders[(int64_t) path.PathID] = info;
			path.DBNextRow();
		}
	}
	std::map<int64_t, wxString> volumePaths;
	{
		CVolumes vol;
		vol.DBStartQueryListVolumes();
		while( !vol.IsEOF() ) {
			volumePaths[(int64_t) vol.VolumeID] = vol.PhysicalPath;
			vol.DBNextRow();
		}
	}
	std::map<int64_t, wxString> pathCache;

	std::vector<wxString> keys;
		keys.push_back( wxT("path") );
	CCliRowWriter writer( m_CliFormat, keys );
	CFiles files;
	CNullableLong volumeFilter;
	if( volumeID > 0 )
		volumeFilter = CNullableLong( volumeID );
	files.DBStartSearchVolumeFilesSQL( volumeFilter, wh );
	while( !files.IsEOF() ) {
		// skip the folder rows and the virtual folders created by the user
		if( !files.PathID.IsNull() && !files.IsFolder() ) {
			const wxString filePath = GetPhysicalPath( (int64_t) files.PathID, folders, volumePaths, pathCache );
			if( PathIsInside( filePath, folderPath ) )
				writer.WriteRow( JoinPath( filePath, files.FileName ) );
		}
		files.DBNextRow();
	}
	return 0;
}

int CVvvApp::CliExport() {
	wxString separator = m_CliSeparator;
	if( separator.empty() )
		separator = wxT(",");
	if( separator == wxT("tab") )
		separator = wxT("\t");

	// resolve the requested scope before creating or truncating the output
	// file: a wrong volume, path or virtual folder must not destroy an
	// existing file
	int64_t virtualFolderID = -1;
	if( !m_CliVirtualPath.empty() ) {
		virtualFolderID = FindVirtualFolderID( m_CliVirtualPath );
		if( virtualFolderID < 0 ) {
			CUtils::MsgStderr( _("The virtual folder was not found: ") + m_CliVirtualPath );
			return 2;
		}
	}
	int64_t volumeID = -1;	// -1: all volumes
	int64_t folderID = -1;	// -1: the whole volume
	wxString folderPath;	// relative to the volume, for the Path column
	if( virtualFolderID < 0 && !m_CliVolumeName.empty() ) {
		CVolumes vol;
		vol.VolumeName = m_CliVolumeName;
		volumeID = vol.GetIDFromName();
		if( volumeID < 0 ) {
			CUtils::MsgStderr( _("Volume name not found") );
			return 2;
		}
		if( !m_CliVolumePath.empty() ) {
			CVolumes volume( volumeID );
			folderPath = volume.PhysicalPath;
			folderID = FindFolderID( volumeID, volume.PhysicalPath, m_CliVolumePath, folderPath );
			if( folderID < 0 ) {
				CUtils::MsgStderr( _("The path was not found in the volume") );
				return 2;
			}
			// the path column is relative to the volume
			wxString relative = folderPath.Mid( volume.PhysicalPath.length() );
			while( relative.StartsWith( wxFileName::GetPathSeparator() ) )
				relative = relative.Mid( 1 );
			folderPath = relative;
		}
	}

	// the output can be a file or the standard output
	wxFFileOutputStream* fileOutput = NULL;
	wxTextOutputStream* csvOutput = NULL;
	if( !m_CliOutputFile.empty() ) {
		fileOutput = new wxFFileOutputStream( m_CliOutputFile );
		if( !fileOutput->IsOk() ) {
			CUtils::MsgStderr( _("Unable to create the file.") );
			delete fileOutput;
			return 2;
		}
		csvOutput = new wxTextOutputStream( *fileOutput );

		// the text stream writes UTF-8; the BOM lets spreadsheet programs read
		// non-Latin characters correctly (the GUI export does the same)
		*csvOutput << wxT("\uFEFF");
	}

	if( !m_CliNoHeaders ) {
		if( virtualFolderID >= 0 )
			WriteCsvLine( csvOutput, _("Name") + separator + _("Size") + separator + _("Ext") + separator
				+ _("Last modified") + separator + _("PhysicalPath") + separator + _("Description") );
		else
			WriteCsvLine( csvOutput, _("Volume") + separator + _("Path") + separator + _("Name") + separator
				+ _("Size") + separator + _("Ext") + separator + _("Last modified") + separator + _("Description") );
	}

	if( virtualFolderID >= 0 ) {
		ExportVirtualFolderRows( csvOutput, separator, virtualFolderID );
	}
	else if( volumeID < 0 ) {
		// all volumes
		CVolumes vol;
		vol.DBStartQueryListVolumes();
		while( !vol.IsEOF() ) {
			ExportVolume( csvOutput, separator, (int64_t) vol.VolumeID, -1, wxEmptyString );
			vol.DBNextRow();
		}
	}
	else {
		ExportVolume( csvOutput, separator, volumeID, folderID, folderPath );
	}

	delete csvOutput;
	delete fileOutput;
	return 0;
}

int CVvvApp::CliBackup() {
	// the existence check uses this computer's file system: it is only
	// meaningful for an embedded catalog or a server on localhost, because
	// the backup path of a remote server lives on that server
	const bool localFile = !m_ConnectionData.connectToServer || m_ConnectionData.IsLocalhost();
	if( localFile && wxFileExists( m_CliBackupFile ) ) {
		CUtils::MsgStderr( _("The backup file already exists: ") + m_CliBackupFile );
		return 2;
	}
	if( localFile ) {
		wxFileName backupFn( m_CliBackupFile );
		wxString parent = backupFn.GetPath();
		if( parent.empty() )
			parent = wxT(".");
		if( !wxDirExists( parent ) ) {
			CUtils::MsgStderr( _("Unable to back up the catalog to: ") + m_CliBackupFile );
			return 2;
		}
	}

	wxString serverName, userName, password;
	m_ConnectionData.GetConnectionData( serverName, userName, password );
	try {
		CBaseDB::BackupFirebirdDatabase( serverName, userName, password, m_CliBackupFile, CBaseDB::GetDatabase()->GetDatabaseName() );
	}
	catch( IBPP::Exception& ) {
		CUtils::MsgStderr( _("Unable to back up the catalog to: ") + m_CliBackupFile );
		return 2;
	}
	if( !m_CliQuiet )
		CUtils::MsgStdout( _("Backup completed: ") + m_CliBackupFile );
	return 0;
}

int CVvvApp::CliRestore() {
	if( !wxFileExists( m_CliBackupFile ) ) {
		CUtils::MsgStderr( _("The backup file does not exist: ") + m_CliBackupFile );
		return 2;
	}
	if( wxFileExists( m_CliTargetFile ) ) {
		CUtils::MsgStderr( _("The catalog file already exists: ") + m_CliTargetFile );
		return 2;
	}

	// check that the file can be created
	{
		wxFile f;
		wxLogNull ln;
		if( !f.Create( m_CliTargetFile ) ) {
			CUtils::MsgStderr( _("Unable to create the file: ") + m_CliTargetFile );
			return 2;
		}
		f.Close();
		wxRemoveFile( m_CliTargetFile );
	}

	// the restore runs on this machine: use the embedded server's credentials
	try {
		CBaseDB::CreateFirebirdDatabaseOnDisk( wxEmptyString, wxT("SYSDBA"), wxT("masterkey"), m_CliBackupFile, m_CliTargetFile );
	}
	catch( IBPP::Exception& ) {
		// the target did not exist before this command: remove a partial file
		if( wxFileExists( m_CliTargetFile ) ) {
			wxLogNull logNo;
			wxRemoveFile( m_CliTargetFile );
		}
		CUtils::MsgStderr( _("Unable to restore the catalog from: ") + m_CliBackupFile );
		return 2;
	}
	CUtils::NormalizeRestoredFileName( m_CliTargetFile );
	if( !m_CliQuiet )
		CUtils::MsgStdout( _("Restore completed: ") + m_CliTargetFile );
	return 0;
}

// Tables whose row counts are compared between the original and the compacted
// catalog (the same list as the GUI compaction in mainframe.cpp).
static const wxChar* CompactTables[] = {
	wxT("VOLUMES"), wxT("PATHS"), wxT("FILES"), wxT("FILES_AUDIO_METADATA"),
	wxT("VIRTUAL_PATHS"), wxT("VIRTUAL_FILES"), wxT("SERVICE")
};

// counts the rows of a table; throws in case of errors
static wxLongLong CompactCountRows( IBPP::Database& ibdb, const wxChar* table ) {
	IBPP::Transaction tr = IBPP::TransactionFactory( ibdb, IBPP::amRead );
	tr->Start();
	IBPP::Statement st = IBPP::StatementFactory( ibdb, tr );
	wxString sql = wxString( wxT("select count(*) as N from ") ) + table;
	st->Prepare( CUtils::wx2std( sql ) );
	st->Execute();
	st->Fetch();
	int64_t n;
	st->Get( "N", n );
	tr->Commit();
	return (wxLongLong) n;
}

int CVvvApp::CliCompact() {
	// compaction creates and renames files next to the catalog: that only
	// works for an embedded catalog or a server on localhost (same as the GUI)
	if( m_ConnectionData.connectToServer && !m_ConnectionData.IsLocalhost() ) {
		CUtils::MsgStderr( _("Unable to compact a catalog on a database server on another computer. Run the command on the server instead.") );
		return 2;
	}
	CBaseDB* db = CBaseDB::GetDatabase();
	const wxString databaseName = db->GetDatabaseName();
	// the file operations below need an absolute path: the database name can
	// be relative when the catalog was opened with a relative file name
	wxFileName catFn( databaseName );
	catFn.MakeAbsolute( CliWorkingDirectory() );
	const wxString catalogName = catFn.GetFullPath();

	// the sizes and names of all the involved files
	wxULongLong oldSize;
	{
		wxLogNull ln;
		oldSize = wxFileName::GetSize( catalogName );
	}
	const wxString path = catFn.GetPath( wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR );
	const wxString baseName = catFn.GetName();
	const wxString sep = wxString( wxFileName::GetPathSeparator() );
	const wxString bakFile = path + baseName + wxT(".pre-compact.bak");
	const wxString workDir = path + baseName + wxT("-compact-") + wxDateTime::Now().Format( wxT("%Y%m%d-%H%M%S") );

	if( wxFileExists( bakFile ) ) {
		CUtils::MsgStderr( _("Unable to compact: a backup of a previous compaction is still present: ") + bakFile );
		return 2;
	}

	// the backup plus the rebuilt catalog need roughly the size of the current
	// file, refuse in advance if the drive does not have that much space
	const double neededBytes = oldSize.ToDouble() * 2.0;
	wxLongLong totalDisk = 0, freeDisk = 0;
	if( neededBytes > 0 && wxGetDiskSpace( path, &totalDisk, &freeDisk ) && freeDisk > 0 ) {
		if( freeDisk.ToDouble() < neededBytes ) {
			CUtils::MsgStderr( wxString::Format( _("Unable to compact: not enough free space in %s."), path.c_str() ) );
			return 2;
		}
	}

	bool originalRenamed = false;	// the original catalog has been renamed to bakFile
	try {
		if( !wxFileName::Mkdir( workDir ) )
			throw wxString( _("Unable to create the temporary folder: ") + workDir );

		wxString serverName, userName, password;
		m_ConnectionData.GetConnectionData( serverName, userName, password );
		const wxString backupFile = workDir + sep + wxT("compact.fbk");
		const wxString tempFile = workDir + sep + baseName + wxT("-compact.vvv");

		// backup the open catalog and rebuild it
		CBaseDB::BackupFirebirdDatabase( serverName, userName, password, backupFile, databaseName );
		CBaseDB::CreateFirebirdDatabaseOnDisk( serverName, userName, password, backupFile, tempFile );
		CUtils::NormalizeRestoredFileName( tempFile );

		// verify that the rebuilt catalog contains the same data: compare the
		// row counts of every table
		IBPP::Database origDb = ( (CFirebirdDB*) db )->GetIBPPDB();
		IBPP::Database newDb = IBPP::DatabaseFactory( CUtils::wx2std( serverName ), CUtils::wx2std( tempFile ), CUtils::wx2std( userName ), CUtils::wx2std( password ) );
		newDb->Connect();
		wxString mismatch;
		for( size_t i = 0; i < WXSIZEOF( CompactTables ); i++ ) {
			wxLongLong n1 = CompactCountRows( origDb, CompactTables[i] );
			wxLongLong n2 = CompactCountRows( newDb, CompactTables[i] );
			if( n1 != n2 )
				mismatch += wxString( wxT("\n    ") ) + CompactTables[i] + wxT(": ") + n1.ToString() + wxT(" / ") + n2.ToString();
		}
		newDb->Disconnect();

		if( !mismatch.empty() )
			throw wxString( _("Compaction failed: the row counts of the rebuilt catalog do not match the original.") + mismatch );

		// close the catalog: the file must not be in use while it is renamed
		db->Disconnect();
		CBaseDB::DeleteFirebirdDatabase();

		// swap the files
		if( !wxRenameFile( catalogName, bakFile, false ) )
			throw wxString( _("Unable to rename the catalog file to: ") + bakFile + _(". Nothing has been removed: the catalog file is unchanged.") );
		originalRenamed = true;
		if( !wxRenameFile( tempFile, catalogName, false ) ) {
			// put the original back in place
			if( !wxRenameFile( bakFile, catalogName, false ) )
				throw wxString( _("Unable to return the original catalog into place after a failed rename: ") + bakFile );
			originalRenamed = false;
			throw wxString( _("Unable to rename the compacted catalog into place: ") + catalogName + _(". The original catalog has been left in place, unchanged.") );
		}
		originalRenamed = false;	// the compacted file is now the catalog
	}
	catch( wxString& msg ) {
		if( originalRenamed )
			wxRenameFile( bakFile, catalogName, false );
		wxLogNull logNo;	// suppress the file-level errors of the removal
		wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		CUtils::MsgStderr( msg );
		return 2;
	}
	catch( IBPP::Exception& e ) {
		if( originalRenamed )
			wxRenameFile( bakFile, catalogName, false );
		wxLogNull logNo;
		wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		CUtils::MsgStderr( _("Compaction failed. The original catalog has been left in place, unchanged.\n\n") + CUtils::std2wx( e.ErrorMessage() ) );
		return 2;
	}

	// the work folder is not needed anymore; the engine can hold the files
	// for a short while, so retry the removal a few times
	{
		wxLogNull logNo;
		bool removed = wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		for( int retry = 0; !removed && retry < 5; retry++ ) {
			wxMilliSleep( 400 );
			removed = wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		}
		if( !removed )
			CUtils::MsgStderr( _("Unable to remove the temporary folder: ") + workDir );
	}

	wxULongLong newSize;
	{
		wxLogNull ln;
		newSize = wxFileName::GetSize( catalogName );
	}
	if( !m_CliQuiet ) {
		CUtils::MsgStdout( _("Compaction completed: ")
			+ CUtils::HumanReadableFileSize( wxLongLong( (wxLongLong_t) oldSize.GetValue() ) )
			+ wxT(" -> ") + CUtils::HumanReadableFileSize( wxLongLong( (wxLongLong_t) newSize.GetValue() ) ) );
		CUtils::MsgStdout( _("The pre-compaction catalog has been kept as: ") + bakFile );
	}
	return 0;
}

// The conversion helpers below are the same as in mainframe.cpp: the GUI
// conversion runs from an open window, the command line one has no window.

// builds a quoted command line of a helper tool call
static wxString HelperCommand( const wxChar* const* args ) {
	wxString cmd;
	for( int i = 0; args[i] != NULL; i++ ) {
		if( !cmd.empty() ) cmd += wxT(" ");
		cmd += wxT("\"") + wxString( args[i] ) + wxT("\"");
	}
	return cmd;
}

// returns a unique name for the old catalog next to fileName:
// <name>-vvv15.vvv, then <name>-vvv15 (2).vvv, (3), ...
static wxString OldCatalogUniqueName( const wxString& fileName ) {
	wxFileName fn( fileName );
	wxString path = fn.GetPath( wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR );
	wxString oldFile = path + fn.GetName() + wxT("-vvv15.vvv");
	if( !wxFileExists( oldFile ) ) return oldFile;
	for( int i = 2; ; i++ ) {
		wxString candidate = path + fn.GetName() + wxString::Format( wxT("-vvv15 (%d).vvv"), i );
		if( !wxFileExists( candidate ) ) return candidate;
	}
}

// locates a tool (gbak, isql) of the bundled old-engine helper folder, which is
// next to the application: <data>/firebird-2.5/gbak(.exe), or the layout of a
// Linux Firebird tarball: <data>/firebird-2.5/bin/gbak
static wxString OldCatalogHelperTool( const wxString& helperDir, const wxString& tool ) {
	wxString sep = wxString( wxFileName::GetPathSeparator() );
#ifdef __WXMSW__
	wxString ext = wxT(".exe");
#else
	wxString ext = wxEmptyString;
#endif
	wxString p = helperDir + sep + tool + ext;
	if( wxFileExists( p ) ) return p;
	return helperDir + sep + wxT("bin") + sep + tool + ext;
}

// returns the number of the last output line that contains nothing but digits,
// or -1 when the output has no such line (the table does not exist or isql failed)
static wxLongLong ParseIsqlCount( const wxString& outFile ) {
	wxTextFile tf;
	if( !tf.Open( outFile ) ) return -1;
	wxLongLong count = -1;
	for( size_t i = 0; i < tf.GetLineCount(); i++ ) {
		wxString line = tf[i].Trim( true ).Trim( false );
		if( line.empty() ) continue;
		bool digitsOnly = true;
		for( size_t c = 0; c < line.Length(); c++ ) {
			if( line[c] < wxT('0') || line[c] > wxT('9') ) {
				digitsOnly = false;
				break;
			}
		}
		if( digitsOnly ) count = wxAtoi( line );
	}
	return count;
}

int CVvvApp::CliConvert() {
#ifdef __WXMAC__
	// macOS does not ship the Firebird 2.5 conversion helper; the graphical
	// interface converts through convert-old-catalog.sh instead
	CUtils::MsgStderr( _("The convert command is not available on macOS. Open the catalog with the graphical interface to convert it.") );
	return 2;
#else
	const wxString fileName = m_CliTargetFile;
	if( !wxFileExists( fileName ) ) {
		CUtils::MsgStderr( _("The catalog file does not exist: ") + fileName );
		return 2;
	}

	// resolve the target to an absolute path: the helper tools and the file
	// operations below run with an explicit path, not a relative name
	wxFileName catFn( fileName );
	catFn.MakeAbsolute( CliWorkingDirectory() );
	const wxString absoluteFile = catFn.GetFullPath();

	// the old engine that reads the ODS 11 catalog is a helper folder next to
	// the application
	wxString dataDir = CUtils::GetDataFilesPath();
	if( !dataDir.EndsWith( wxFileName::GetPathSeparator() ) )
		dataDir += wxFileName::GetPathSeparator();
	const wxString helperDir = dataDir + wxT("firebird-2.5");
	const wxString gbakExe = OldCatalogHelperTool( helperDir, wxT("gbak") );
	const wxString isqlExe = OldCatalogHelperTool( helperDir, wxT("isql") );
	if( !wxFileExists( gbakExe ) || !wxFileExists( isqlExe ) ) {
		CUtils::MsgStderr( _("Unable to convert: the conversion helper is missing in the program folder: ") + helperDir );
		return 2;
	}

	// sizes and names of all the involved files
	wxULongLong oldSize;
	{
		wxLogNull ln;
		oldSize = wxFileName::GetSize( absoluteFile );
	}
	const wxString path = catFn.GetPath( wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR );
	const wxString baseName = catFn.GetName();
	const wxString sep = wxString( wxFileName::GetPathSeparator() );
	const wxString oldFile = OldCatalogUniqueName( absoluteFile );
	const wxString workDir = path + baseName + wxT("-convert-") + wxDateTime::Now().Format( wxT("%Y%m%d-%H%M%S") );

	// the backup plus the rebuilt catalog need roughly the size of the old
	// catalog; refuse in advance if the drive does not have that much space
	const double neededBytes = oldSize.ToDouble() * 2.0;
	wxLongLong totalDisk = 0, freeDisk = 0;
	if( neededBytes > 0 && wxGetDiskSpace( path, &totalDisk, &freeDisk ) && freeDisk > 0 ) {
		if( freeDisk.ToDouble() < neededBytes ) {
			CUtils::MsgStderr( wxString::Format( _("Unable to convert: not enough free space in %s."), path.c_str() ) );
			return 2;
		}
	}

	bool originalRenamed = false;	// the old catalog has been renamed to oldFile
	try {
		if( !wxFileName::Mkdir( workDir ) )
			throw wxString( _("Unable to create the temporary folder: ") + workDir );

		const wxString backupFile = workDir + sep + wxT("convert.fbk");
		const wxString tempFile = workDir + sep + baseName + wxT("-fb5.vvv");

		// backup the old catalog with the bundled old engine; the source is
		// only read, the output goes into the temporary work folder
		const wxChar* gbakArgs[] = {
			gbakExe.c_str(), wxT("-b"), wxT("-g"),
			absoluteFile.c_str(), backupFile.c_str(),
			wxT("-user"), wxT("SYSDBA"), wxT("-password"), wxT("masterkey"), NULL
		};
		wxArrayString backupOutput, backupErrors;
		long rc = wxExecute( HelperCommand( gbakArgs ), backupOutput, backupErrors, wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE );
		if( rc != 0 || !wxFileExists( backupFile ) ) {
			wxString log;
			for( size_t i = 0; i < backupOutput.size(); i++ ) log += backupOutput[i] + wxT("\n");
			for( size_t i = 0; i < backupErrors.size(); i++ ) log += backupErrors[i] + wxT("\n");
			throw wxString( _("Unable to backup the old catalog. The original file has not been modified.\n\n") + log.Right( 1500 ) );
		}

		// restore the backup with the current engine into a temporary file
		CBaseDB::CreateFirebirdDatabaseOnDisk( wxEmptyString, wxT("SYSDBA"), wxT("masterkey"), backupFile, tempFile );
		CUtils::NormalizeRestoredFileName( tempFile );

		// verify that the rebuilt catalog contains the same data: compare the
		// row counts of every table. The old counts are read with the helper
		// isql from the original file; a table without a count (a very old
		// catalog, or an error) counts as a mismatch
		IBPP::Database newDb = IBPP::DatabaseFactory( "", CUtils::wx2std( tempFile ), "SYSDBA", "masterkey" );
		newDb->Connect();
		wxString mismatch;
		for( size_t i = 0; i < WXSIZEOF( CompactTables ); i++ ) {
			wxString sqlFile = workDir + sep + wxT("count.sql");
			wxString outFile = workDir + sep + wxT("count.out");
			{
				wxFFile sql( sqlFile, wxT("w") );
				sql.Write( wxString( wxT("select count(*) as N from ") ) + CompactTables[i] + wxT(";\nquit;\n") );
			}
			const wxChar* isqlArgs[] = {
				isqlExe.c_str(), wxT("-q"),
				wxT("-user"), wxT("SYSDBA"), wxT("-password"), wxT("masterkey"),
				absoluteFile.c_str(), wxT("-i"), sqlFile.c_str(), wxT("-o"), outFile.c_str(), NULL
			};
			wxExecute( HelperCommand( isqlArgs ), wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE );
			wxLongLong nOld = ParseIsqlCount( outFile );
			wxRemoveFile( outFile );

			wxLongLong nNew = CompactCountRows( newDb, CompactTables[i] );
			if( nOld == -1 || nOld != nNew )
				mismatch += wxString( wxT("\n    ") ) + CompactTables[i] + wxT(": ")
					+ ( nOld == -1 ? wxString( wxT("(missing)") ) : nOld.ToString() ) + wxT(" / ") + nNew.ToString();
			wxRemoveFile( sqlFile );
		}
		newDb->Disconnect();

		if( !mismatch.empty() )
			throw wxString( _("Conversion failed: the row counts of the rebuilt catalog do not match the old one. Nothing was replaced.") + mismatch );

		// swap the files: the old catalog gets a unique <name>-vvv15.vvv name,
		// so VVV 1.5 can still open it, and the converted file takes its name
		if( !wxRenameFile( absoluteFile, oldFile, false ) )
			throw wxString( _("Unable to rename the old catalog to: ") + oldFile + _(". Nothing has been removed: the catalog file is unchanged.") );
		originalRenamed = true;
		if( !wxRenameFile( tempFile, absoluteFile, false ) ) {
			// put the original back in place
			if( !wxRenameFile( oldFile, absoluteFile, false ) )
				throw wxString( _("Unable to return the old catalog into place after a failed rename: ") + oldFile );
			originalRenamed = false;
			throw wxString( _("Unable to rename the converted catalog into place: ") + absoluteFile + _(". The old catalog has been left in place, unchanged.") );
		}
		originalRenamed = false;	// the converted file is now the catalog
	}
	catch( wxString& msg ) {
		if( originalRenamed )
			wxRenameFile( oldFile, absoluteFile, false );
		wxLogNull logNo;	// suppress the file-level errors of the removal
		wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		CUtils::MsgStderr( msg );
		return 2;
	}
	catch( IBPP::Exception& e ) {
		if( originalRenamed )
			wxRenameFile( oldFile, absoluteFile, false );
		wxLogNull logNo;
		wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		CUtils::MsgStderr( _("Conversion failed. The original catalog has been left in place, unchanged.\n\n") + CUtils::std2wx( e.ErrorMessage() ) );
		return 2;
	}

	// the work folder is not needed anymore; the engine can hold the files for
	// a short while, so retry the removal a few times
	{
		wxLogNull logNo;
		bool removed = wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		for( int retry = 0; !removed && retry < 5; retry++ ) {
			wxMilliSleep( 400 );
			removed = wxFileName::Rmdir( workDir, wxPATH_RMDIR_RECURSIVE );
		}
		if( !removed )
			CUtils::MsgStderr( _("Unable to remove the temporary folder: ") + workDir );
	}

	wxULongLong newSize;
	{
		wxLogNull ln;
		newSize = wxFileName::GetSize( absoluteFile );
	}
	if( !m_CliQuiet ) {
		CUtils::MsgStdout( _("Conversion completed: ")
			+ CUtils::HumanReadableFileSize( wxLongLong( (wxLongLong_t) oldSize.GetValue() ) )
			+ wxT(" -> ") + CUtils::HumanReadableFileSize( wxLongLong( (wxLongLong_t) newSize.GetValue() ) ) );
		CUtils::MsgStdout( _("The old catalog has been kept as: ") + oldFile );
	}
	return 0;
#endif
}

void CVvvApp::PrintScanCounts( const wxString& title, long added, long updated, long deleted, long deletedFolders, long unchanged ) {
	if( m_CliQuiet )
		return;
	const long counts[] = { added, updated, deleted, deletedFolders, unchanged };
	const wxString labels[] = { _("added"), _("updated"), _("deleted"), _("folders deleted"), _("unchanged") };
	const int countCount = WXSIZEOF( counts );

	// all numbers are right aligned: pad them to the width of the widest one
	int width = 1;
	for( int i = 0; i < countCount; i++ ) {
		const int digits = wxString::Format( wxT("%ld"), counts[i] ).length();
		if( digits > width )
			width = digits;
	}

	CUtils::MsgStdout( title + wxT(":") );
	for( int i = 0; i < countCount; i++ )
		CUtils::MsgStdout( PadLeft( wxString::Format( wxT("%ld"), counts[i] ), width ) + wxT(" ") + labels[i] );
}

#ifdef __WXGTK__
// wxEntry's char** overload converts the arguments with the C locale; on
// Linux/macOS arguments are UTF-8 bytes regardless of LC_ALL/LC_CTYPE. Decode
// them to the wide character argv so command line Unicode names stay intact.
int main( int argc, char** argv )
{
	std::vector<wxString> args;
	args.reserve( argc > 0 ? (size_t) argc : 1 );
	for( int i = 0; i < argc; i++ ) {
		wxString arg;
		if( argv[i] != NULL ) {
			arg = wxString::FromUTF8( argv[i] );
			if( arg.empty() && argv[i][0] != '\0' )
				arg = wxString::From8BitData( argv[i] );
		}
		args.push_back( arg );
	}
	std::vector<wxChar*> wideArgs;
	wideArgs.reserve( args.size() + 1 );
	for( size_t i = 0; i < args.size(); i++ )
		wideArgs.push_back( const_cast<wxChar*>( args[i].wc_str() ) );
	wideArgs.push_back( NULL );
	int wargc = (int) args.size();
	return wxEntry( wargc, wideArgs.data() );
}
#endif

void CVvvApp::HandleEvent(wxEvtHandler* handler, wxEventFunction func, wxEvent& event) const
{
    try {
        wxApp::HandleEvent(handler, func, event);
    }
    catch (const std::exception& e) {
		wxString msg = _("An unexpected error has happened. Here is a description of the error:\n\n");
		msg += CUtils::std2wx(e.what());
		wxLogError( wxT("%s"), msg.c_str() );
    }
}


