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
// Name:        vvv.h
// Purpose:     
// Author:      
// Modified by: 
// Created:     29/12/2006 11:55:13
// RCS-ID:      
// Copyright:   
// Licence:     
/////////////////////////////////////////////////////////////////////////////

#ifndef _VVV_H_
#define _VVV_H_

#if defined(__GNUG__) && !defined(NO_GCC_PRAGMA)
#pragma interface "vvv.h"
#endif

/*!
 * Includes
 */

////@begin includes
#include "wx/image.h"
#include "mainframe.h"
////@end includes
#include "wx/filename.h"
#include "wx/arrstr.h"

#include "wx/help.h"
#include "wx/html/helpctrl.h"
#include "wx/fs_zip.h"

/*!
 * Forward declarations
 */

////@begin forward declarations
////@end forward declarations

class wxCmdLineParser;
class wxAppTraits;

/*!
 * Control identifiers
 */

////@begin control identifiers
////@end control identifiers

/*!
 * CVvvApp class declaration
 */

class CVvvApp: public wxApp
{    
    DECLARE_CLASS( CVvvApp )
    DECLARE_EVENT_TABLE()

public:
    /// Constructor
    CVvvApp();

    /// Initialises member variables
    void Init();

    /// Initialises the application
    virtual bool OnInit();

	// skip GTK/GUI initialization for command line invocations on wxGTK
	virtual bool Initialize( int& argc, wxChar **argv );
	virtual void CleanUp();

	// derived to add exception handling
	virtual int OnRun();
	virtual bool OnExceptionInMainLoop();
	virtual void HandleEvent(wxEvtHandler* handler, wxEventFunction func, wxEvent& event) const;

    /// Called on exit
    virtual int OnExit();

	// returns the name of the catalog passed in the command line (or "" if none)
	// Returns the catalog name from the command line. Local names are resolved
	// to absolute paths; server names are server-side paths or aliases.
	wxString GetParameterCatalog( bool remote = false ) {
		wxString name = m_CatalogName;
		if( !remote && !name.empty() ) {
			wxFileName fName( name );
			fName.Normalize( wxPATH_NORM_LONG | wxPATH_NORM_DOTS | wxPATH_NORM_TILDE | wxPATH_NORM_ABSOLUTE );
			name = fName.GetFullPath();
		}
		return name;
	}

	// return the name of the settings file (or "" if none). used for the portable version
	wxString GetSettingsFileName() { return m_SettingsFileName; }

	// return the name of the default data folder (or "" if none). used for the portable version
	wxString GetDefaultDataFolder() { return m_DefaultDataFolder; }

	wxHtmlHelpController *GetHelpController() { return m_HelpController; }
//	wxHelpController *GetHelpController() { return m_HelpController; }

////@begin CVvvApp event handler declarations

////@end CVvvApp event handler declarations

////@begin CVvvApp member function declarations

////@end CVvvApp member function declarations

////@begin CVvvApp member variables
////@end CVvvApp member variables


private:

	// the commands available from the command line (no GUI)
	enum CliCommand {
		cliNoCommand,		// start the GUI
		cliUpdateVolume,
		cliCatalogVolume,
		cliRemoveVolume,
		cliRenameVolume,
		cliInfo,
		cliList,
		cliSearch,
		cliExport,
		cliBackup,
		cliRestore,
		cliCompact,
		cliConvert,
		cliShell
	};

	// maps a command word to the command, cliNoCommand if it is not a command
	static CliCommand CommandFromName( const wxString& name );
	// true when the raw arguments select a command line invocation (no GUI)
	static bool IsCliInvocation( int argc, wxChar **argv );
	// use console traits in headless CLI runs so wxWidgets never touches GTK
	virtual wxAppTraits *CreateTraits() override;
	// detailed help for one command, or an empty string if none
	static wxString CommandHelp( CliCommand cmd );
	// the command word, for the log file
	static wxString CommandName( CliCommand cmd );
	// runs the command given on the command line, returns the exit code
	int RunCliCommand();
	// opens the catalog if needed and runs m_CliCommand; throws on errors
	int ExecuteCliCommand();
	// opens a catalog without creating the main window (command line
	// commands need the database only), returns false on failure
	bool OpenCatalogHeadless( const wxString& catalogName );
	// the single commands, each returns the exit code
	int CliUpdateVolume();
	int CliCatalogVolume();
	int CliRemoveVolume();
	int CliRenameVolume();
	int CliInfo();
	int CliList();
	int CliSearch();
	int CliExport();
	int CliBackup();
	int CliRestore();
	int CliCompact();
	int CliConvert();
	int CliShell();
	// runs one line typed in the shell, returns false when the shell must end;
	// exitCode receives the exit code of the line
	bool RunShellLine( const wxString& catalogName, const wxString& cmdLine, int& exitCode );
	// the browse built-ins (cd, ls, pwd); returns true when the line was one
	bool RunShellBuiltin( const wxArrayString& tokens, int& exitCode );
	int ShellList( bool plain );
	int ShellChangeDir( const wxString& target );
	// the current location: "/" for the volume list, else volume\folder
	wxString ShellLocation();
	// tab completion for the interactive shell: returns complete input lines
	wxArrayString ShellComplete( const wxString& line );
	// reads the parameters of m_CliCommand from cmdParser, starting at
	// paramIndex (right after the catalog); returns an error message or an
	// empty string
	wxString ReadCommandParameters( wxCmdLineParser& cmdParser, size_t paramIndex );
	// prints the result line of a catalog/update scan (nothing with --quiet)
	void PrintScanCounts( const wxString& title, long added, long updated, long deleted, long deletedFolders, long unchanged );

	// pointer to the main frame of the program
	CMainFrame* mainWindow;

	wxLocale m_locale;

	// name of the catalog passed in the command line
	wxString m_CatalogName;

	// name of the file used to store the program's settings. Used only for the portable version.
	wxString m_SettingsFileName;

	// name of the default folder when creating a new catalog. Used for the portable version.
	wxString m_DefaultDataFolder;

	// the command given on the command line, cliNoCommand starts the GUI
	CliCommand m_CliCommand;
	// parameters of the command
	wxString m_CliVolumeName;
	wxString m_CliNewName;
	wxString m_CliVolumePath;
	wxString m_CliSearchText;
	wxString m_CliSearchMode;
	wxString m_CliOutputFile;
	wxString m_CliSeparator;
	bool m_CliNoHeaders;
	wxString m_CliBackupFile;
	wxString m_CliTargetFile;
	wxString m_CliVirtualPath;	// virtual folder path for export --virtual
	wxString m_CliFormat;	// text (default), json or csv
	wxString m_CliLogFile;
	bool m_CliQuiet;	// true: no success messages
	// the shell's current location: an empty volume name is the volume list
	wxString m_ShellVolumeName;
	wxString m_ShellFolderPath;	// relative to the volume root, empty = root
	// the quiet and log settings of the shell command, used as the defaults
	// for each line typed in the shell
	bool m_ShellQuiet;
	wxString m_ShellLogFile;
	// the database connection settings, used when no main window is created
	CMainFrame::CDBConnectionData m_ConnectionData;
	bool m_CliNoAudio;
	bool m_CliRecursive;
	bool m_CliFolders;
	bool m_CliNoFiles;
	bool m_CliPlain;	// name-only listing instead of the detailed columns
	// >= 0: do not start the GUI (help, version or command-line error),
	// exit with this code instead
	int m_CliEarlyExitCode;


	// true when wxGTK skipped the GUI initialization for a command line run
	bool m_headlessCli;

	// help controller
	wxHtmlHelpController *m_HelpController;
//	wxHelpController *m_HelpController;
};

/*!
 * Application instance declaration 
 */

////@begin declare app
DECLARE_APP(CVvvApp)
////@end declare app


#endif
    // _VVV_H_
