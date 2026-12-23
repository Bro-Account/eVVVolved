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

int main( int argc, char** argv ) {
	return wxEntry( argc, argv );
}
