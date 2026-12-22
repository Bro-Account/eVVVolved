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
#include "wx/filename.h"
#include "wx/filefn.h"
#include "wx/sysopt.h"
#include "wx/stdpaths.h"
#include "wx/config.h"
#include "wx/fileconf.h"

#include "vvv.h"
#include "catalog_volume_functions.h"
#include "data_interface/base_db.h"
#include "data_interface/data_error.h"
#include "chooselang.h"

#ifdef __WXMSW__
#include "wx/msw/wrapwin.h"
#include "windows_specific.h"
#include <stdio.h>
#endif

////@begin XPM images
////@end XPM images

/*!
 * Application instance implementation
 */

////@begin implement app
IMPLEMENT_APP( CVvvApp )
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
	{ wxCMD_LINE_OPTION, NULL, "name", "volume name for the catalog command (default: the volume label)", wxCMD_LINE_VAL_STRING, 0 },
	{ wxCMD_LINE_PARAM, NULL, NULL, "command and its parameters, or a catalog to open", wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL | wxCMD_LINE_PARAM_MULTIPLE },
	{ wxCMD_LINE_NONE }
};

#ifdef __WXMSW__
// The program is a GUI subsystem executable: when it is started from a
// console it has no console of its own, so attach to the parent one to make
// the output of the command-line commands visible. If the output is already
// redirected, keep the redirection.
static void AttachToParentConsole() {
	const HANDLE out = GetStdHandle( STD_OUTPUT_HANDLE );
	if( out != NULL && out != INVALID_HANDLE_VALUE )
		return;
	if( !AttachConsole( ATTACH_PARENT_PROCESS ) )
		return;
	FILE* f = NULL;
	freopen_s( &f, "CONOUT$", "w", stdout );
	freopen_s( &f, "CONOUT$", "w", stderr );
}
#endif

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
}
/*!
 * Initialisation for CVvvApp
 */

bool CVvvApp::OnInit()
{    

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

	// initialize help
	wxFileSystem::AddHandler( new wxZipFSHandler );
	m_HelpController = new wxHtmlHelpController( wxHF_TOOLBAR | wxHF_CONTENTS | wxHF_SEARCH | wxHF_BOOKMARKS | wxHF_PRINT );
//	m_HelpController = new wxHelpController;
	m_HelpController->Initialize( CUtils::GetHelpFileName() );

	// parse the command line
	m_CatalogName = wxEmptyString;
	m_SettingsFileName = wxEmptyString;
	m_DefaultDataFolder = wxEmptyString;
	m_CliCommand = cliNoCommand;
	m_CliVolumeName = wxEmptyString;
	m_CliVolumePath = wxEmptyString;
	m_CliNoAudio = false;
	m_CliEarlyExitCode = -1;	// no early exit: start the GUI

#ifdef __WXMSW__
	// this is a GUI subsystem executable: when started from a console, borrow
	// its console so the output of the command line commands is visible
	AttachToParentConsole();
#endif

	wxCmdLineParser cmdParser( g_cmdLineDesc, argc, argv );
	cmdParser.AddUsageText( _(
		"\nCommands (without a command the program starts with the graphical interface):\n"
		"  update  <catalog> <volume name> <volume path>\n"
		"          updates the content of a volume\n"
		"  catalog <catalog> <volume path> [--name <volume name>]\n"
		"          adds a new volume to the catalog\n" ) );
	int res;
	{
		wxLogNull log;
		res = cmdParser.Parse( false );
	}
	if( res == -1 || cmdParser.Found( wxT("help") ) ) {
		CUtils::MsgStdout( cmdParser.GetUsageString() );
		m_CliEarlyExitCode = 0;
		return true;
	}
	if( res > 0 ) {
		CUtils::MsgStderr( _("An error happened while parsing the command line") );
		CUtils::MsgStdout( cmdParser.GetUsageString() );
		m_CliEarlyExitCode = 1;
		return true;
	}
	if( cmdParser.Found( wxT("version") ) ) {
		CUtils::MsgStdout( CUtils::GetApplicationName() + wxT(" ") + CUtils::GetApplicationVersion() );
		m_CliEarlyExitCode = 0;
		return true;
	}
	{
		// the first parameter is either a command or the catalog to open in the GUI
		const size_t paramCount = cmdParser.GetParamCount();
		size_t paramIndex = 0;
		m_CliNoAudio = cmdParser.Found( wxT("no-audio") );
		if( paramCount > 0 ) {
			const wxString firstParam = cmdParser.GetParam( 0 );
			if( firstParam == wxT("update") ) {
				m_CliCommand = cliUpdateVolume;
				paramIndex = 1;
			}
			else if( firstParam == wxT("catalog") ) {
				m_CliCommand = cliCatalogVolume;
				paramIndex = 1;
			}
		}

		if( m_CliCommand == cliNoCommand ) {
			// no command: an optional catalog name is opened in the GUI
			// (a typo like "vvv updat catalog ..." cannot be a catalog open:
			// extra parameters would be ignored, so report the unknown command)
			if( paramCount > 1 ) {
				CUtils::MsgStderr( _("Unknown command: ") + cmdParser.GetParam( 0 ) );
				CUtils::MsgStdout( cmdParser.GetUsageString() );
				m_CliEarlyExitCode = 1;
				return true;
			}
			// keep the name as typed: a server catalog is a server-side path
			// or alias, and resolving it on this machine would be wrong
			if( paramCount > 0 )
				m_CatalogName = cmdParser.GetParam( 0 );
		}
		else {
			// command parameters: catalog [volume name] volume path
			if( paramCount > paramIndex )
				m_CatalogName = cmdParser.GetParam( paramIndex );
			paramIndex++;
			if( m_CliCommand == cliUpdateVolume ) {
				if( paramCount > paramIndex )
					m_CliVolumeName = cmdParser.GetParam( paramIndex );
				paramIndex++;
			}
			else {
				// optional for the catalog command
				wxString volumeName;
				if( cmdParser.Found( wxT("name"), &volumeName ) )
					m_CliVolumeName = volumeName;
			}
			if( paramCount > paramIndex )
				m_CliVolumePath = cmdParser.GetParam( paramIndex );
			paramIndex++;

			if( paramCount > paramIndex ) {
				CUtils::MsgStderr( _("Too many parameters on the command line") );
				CUtils::MsgStdout( cmdParser.GetUsageString() );
				m_CliEarlyExitCode = 1;
				return true;
			}
			if( m_CatalogName.empty() || m_CliVolumePath.empty()
				|| ( m_CliCommand == cliUpdateVolume && m_CliVolumeName.empty() ) ) {
				CUtils::MsgStderr( _("Not enough parameters on the command line") );
				CUtils::MsgStdout( cmdParser.GetUsageString() );
				m_CliEarlyExitCode = 1;
				return true;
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

////@begin CVvvApp cleanup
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


int CVvvApp::RunCliCommand() {
	if( CBaseDB::GetDatabase() == NULL ) {
		// opening the catalog failed, the reason has already been reported
		return 2;
	}
	switch( m_CliCommand ) {
		case cliUpdateVolume:
			return CliUpdateVolume();
		case cliCatalogVolume:
			return CliCatalogVolume();
		default:
			return 1;
	}
}

int CVvvApp::CliUpdateVolume() {
	if( !wxDirExists( m_CliVolumePath ) ) {
		CUtils::MsgStderr( _("The volume path does not exists") );
		return 2;
	}

	// The catalog has already been opened (and, if needed, upgraded) by the
	// CMainFrame constructor, which honours the catalog name given on the
	// command line. Just look up the volume and update it.
	CVolumes vol;
	vol.VolumeName = m_CliVolumeName;
	int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return 2;
	}

	CCatalogVolumeFunctions cvf( NULL, !m_CliNoAudio );
	cvf.UpdateVolume( m_CliVolumePath, volumeID );

	PrintScanCounts( wxString::Format( _("Volume \"%s\" updated"), m_CliVolumeName ),
		cvf.GetAddedFiles(), cvf.GetUpdatedFiles(), cvf.GetDeletedFiles(), cvf.GetDeletedFolders(), cvf.GetUnchangedFiles() );
	return 0;
}

int CVvvApp::CliCatalogVolume() {
	if( !wxDirExists( m_CliVolumePath ) ) {
		CUtils::MsgStderr( _("The volume path does not exists") );
		return 2;
	}

	wxString volumeName = m_CliVolumeName;
	if( volumeName.empty() )
		volumeName = DefaultVolumeName( m_CliVolumePath );

	CCatalogVolumeFunctions cvf( NULL, !m_CliNoAudio );
	int64_t volumeID;
	try {
		volumeID = cvf.CatalogVolume( m_CliVolumePath, volumeName );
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

void CVvvApp::PrintScanCounts( const wxString& title, long added, long updated, long deleted, long deletedFolders, long unchanged ) {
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
	for( int i = 0; i < countCount; i++ ) {
		wxString number = wxString::Format( wxT("%ld"), counts[i] );
		if( (int)number.length() < width )
			number.Prepend( wxString( wxT(' '), width - number.length() ) );
		CUtils::MsgStdout( number + wxT(" ") + labels[i] );
	}
}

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


