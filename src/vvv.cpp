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
	{ wxCMD_LINE_PARAM, NULL, NULL, "input catalog", wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL },
	{ wxCMD_LINE_NONE }
};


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
	// available command line options:
	// -s <file name>
	//    specifies the name of a file used to store the program's settings. Used to make VVV a portable app. If relative it is relative to the exe location.
	// -d <folder name>
	//    specifies the default folder when creating a new catalog. Used to make VVV a portable app. If relative it is relative to the exe location.
	// -u
	//    update a volume in command line mode, no GUI
	// -v <volume name>
	//    name of the volume to be updated
	// -vp <volume path>
	//    specifies the path of the volume in the file system. If relative it is relative to the exe location.
	m_CatalogName = wxEmptyString;
	m_SettingsFileName = wxEmptyString;
	m_CLIUpdate = false;
	m_VolumeName = wxEmptyString;
	m_VolumePath = wxEmptyString;
	wxCmdLineParser cmdParser( g_cmdLineDesc, argc, argv );
	cmdParser.AddOption( wxT("s"), wxT("SettingsFile") );
	cmdParser.AddOption( wxT("d"), wxT("DefaultDataFolder") );
	cmdParser.AddSwitch( wxT("u"), wxT("UpdateFromCommandLine") );
	cmdParser.AddOption( wxT("v"), wxT("VolumeName") );
	cmdParser.AddOption( wxT("vp"), wxT("VolumePath") );
	int res;
	{
		wxLogNull log;
		res = cmdParser.Parse( false );
	}
    if( res > 0 ) {
        wxString s;
        s = _("An error happened while parsing the command line") + ": ";
        s << res;
        CUtils::MsgStderr( s );
    }
	if( res == -1 || res > 0 ) {
		m_CatalogName = wxEmptyString;
		m_SettingsFileName = wxEmptyString;
	}
	else {
		if( cmdParser.GetParamCount() > 0 ) {
			// keep the name as typed: a server catalog is a server-side path
			// or alias, and resolving it on this machine would be wrong
			m_CatalogName = cmdParser.GetParam(0);
		}
        else {
			m_CatalogName = wxEmptyString;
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
		if( cmdParser.Found( wxT("u") ) ) {
			m_CLIUpdate = true;
		}
		if( cmdParser.Found( wxT("v"), &m_VolumeName ) ) {
			// nothing to do
		}
		if( cmdParser.Found( wxT("vp"), &m_VolumePath ) ) {
			if( !wxIsAbsolutePath(m_VolumePath) ) {
				// the path must be relative to the application's path
				wxString appPath = wxStandardPaths::Get().GetExecutablePath();
				wxFileName tmp(appPath );
				appPath = tmp.GetPath();	// removes the program's name
				wxFileName fn( m_VolumePath );
				fn.MakeAbsolute( appPath );
				m_VolumePath = fn.GetFullPath();
			}
		}
	}

    // command line update checks
    if( m_CLIUpdate ) {
        // No GUI is shown in this mode: send log messages to stderr instead of
        // a message box, so scripts can see what went wrong.
        delete wxLog::SetActiveTarget( new wxLogStderr() );
        CUtils::SetCommandLineMode( true );

        if( m_CatalogName.IsEmpty() ) {
            CUtils::MsgStderr( _("The command line asks for a volume update but the catalog name is missing") );
        }
        if( m_VolumeName.IsEmpty() ) {
            CUtils::MsgStderr( _("The command line asks for a volume update but the volume name is missing") );
        }
        if( m_VolumePath.IsEmpty() ) {
            CUtils::MsgStderr( _("The command line asks for a volume update but the volume path is missing") );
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

	if( m_CLIUpdate && CBaseDB::GetDatabase() == NULL ) {
		// Opening the catalog failed (OpenDatabase already reported why). Without
		// a database the update cannot run, so do not enter the main loop: a
		// command-line caller would wait forever for the process to finish.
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

	if( m_CLIUpdate ) {
		// update a volume without showing a GUI and return
		try {
			wxString catalogName = GetParameterCatalog( mainWindow != NULL && mainWindow->DBConnectionData.connectToServer );
			return UpdateVolume( catalogName, m_VolumeName, m_VolumePath );
		}
		catch( CDataErrorException& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
			return -1;
		}
		catch( IBPP::Exception& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.ErrorMessage() ) );
			return -1;
		}
		catch( std::exception& e ) {
			CUtils::MsgStderr( CUtils::std2wx( e.what() ) );
			return -1;
		}
		catch( ... ) {
			CUtils::MsgStderr( _( "An unexpected error has occurred." ) );
			return -1;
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


int CVvvApp::UpdateVolume( wxString catalogName, wxString volumeName, wxString volumePath ) {
	if( catalogName.empty() ) {
		CUtils::MsgStderr( _("The catalog name is missing") );
		return -1;
	}
	if( volumeName.empty() ) {
		CUtils::MsgStderr( _("The volume name is missing") );
		return -1;
	}
	if( volumePath.empty() ) {
		CUtils::MsgStderr( _("The volume path is missing") );
		return -1;
	}
	if( !wxDirExists(volumePath) ) {
		CUtils::MsgStderr( _("The volume path does not exists") );
		return -1;
	}

	// The catalog has already been opened (and, if needed, upgraded) by the
	// CMainFrame constructor, which honours the catalog name given on the
	// command line. Just look up the volume and update it.

	// retrieve the volume ID
	CVolumes vol;
	vol.VolumeName = volumeName;
	int64_t volumeID = vol.GetIDFromName();
	if( volumeID < 0 ) {
		CUtils::MsgStderr( _("Volume name not found") );
		return -1;
	}

	// update the volume
	CCatalogVolumeFunctions cvf( NULL, true );
	cvf.UpdateVolume( volumePath, volumeID );

	return 0;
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


