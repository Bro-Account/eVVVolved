/*
	This file is part of eVVVolved (Virtual Volumes View)

	Console entry point for vvvc.exe. Uses the same application code as
	vvv.exe, so the GUI binary stays a pure WIN32 application (no console
	flash when double-clicked) while the command line and interactive shell
	get a real console with stdin, ordered output and %ERRORLEVEL%.
*/

#include "wx/wxprec.h"

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include "wx/init.h"
#include "wx/msw/wrapwin.h"

// wmain gives the full Unicode command line (main's char** argv uses the ANSI
// code page and loses characters outside it).
int wmain( int argc, wchar_t** argv ) {
	// The output is written as UTF-8 bytes (shared with redirected output).
	// An attached console must use the same code page: vvv.cpp switches it
	// after wxWidgets and wxLocale have finished resetting the C locale, since
	// a setlocale call during startup would undo it. The previous code pages
	// are put back here when the program ends so the user's console is left
	// unchanged.
	const UINT oldOutputCP = GetConsoleOutputCP();
	const UINT oldInputCP = GetConsoleCP();
	const int result = wxEntry( argc, argv );
	if( oldOutputCP != 0 )
		SetConsoleOutputCP( oldOutputCP );
	if( oldInputCP != 0 )
		SetConsoleCP( oldInputCP );
	return result;
}
