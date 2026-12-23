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

#ifndef __UTILS_H__
#define __UTILS_H__

// the default color of the folder icons (File-Explorer amber); used by
// CUtils::FolderIconColorFromConfig() and by the options dialog reset button
#define FOLDER_COLOR_DEFAULT wxT("#FFD35C")

#include <cstdint>
#include <wx/string.h>
#include <wx/msgdlg.h>
#include <wx/image.h>
#include <wx/bitmap.h>
#include <wx/artprov.h>
#include <wx/colour.h>
#include <string>

class wxMBConv;

class CUtils
{
public:

	// functions used to convert between std::string e wxString.
	// code "borrowed" from the FlameRobin source code
	static std::string wx2std(const wxString& input, wxMBConv* conv = wxConvCurrent);
	static wxString std2wx(const std::string& input, wxMBConv* conv = wxConvCurrent);

	// functions used to convert between wxString and std::string,
	// used to interface with the database which requires a particular, fixed encodiding
	static std::string DBwx2std(const wxString& input);
	static wxString DBstd2wx(const std::string& input);

	// convert an UTF16 string to a wxString
	static wxString UTF162wx( const char *strUTF16 ); 

	// returns the size of a file in human readable format (KB, MB and so on...)
	static wxString HumanReadableFileSize( wxLongLong size );

	// displays an error message
	static void MsgErr( wxString errMsg );

	// true when running a command-line update: MsgErr writes to stderr instead
	// of showing a message box that a script could not dismiss
	static void SetCommandLineMode( bool on );
	static bool IsCommandLineMode();

	// displays an error message to stderr if available, otherwise uses a message box
	static void MsgStderr( wxString errMsg );

	// writes a line to stdout: results of command line commands
	static void MsgStdout( wxString msg );

	// displays an information message
	static void MsgInfo( wxString infoMsg );

	// ask a question to the user. possible answers: yes or no (default)
	// returns true if the user has chosen yes
	static bool MsgAskNo( wxString msg );

	// ask a question to the user. possible answers: yes (default) or no
	// returns true if the user has chosen yes
	static bool MsgAskYes( wxString msg );

	// returns the application name
	static wxString GetApplicationName(void);

	// returns the application version
	static wxString GetApplicationVersion(void);

	// returns the expected database version
	static int GetExpectedDatabaseVersion(void);

	// returns the first database version that used unicode
	static int GetFirstUnicodeDatabaseVersion(void);

	// converts a long to a string
	static wxString long2string( int64_t val );

	// The Firebird restore service under Windows creates the database file
	// with an all-uppercase name: rename it back to the requested name.
	static void NormalizeRestoredFileName( wxString databaseFile );

	// returns the name of the database containing the catalog structure changes, used to dynamically update a catalog
	static wxString GetStructUpdateDbName(void);
	static wxString GetDataFilesPath(void);

	// encrypts/decrypts a string with a simple XOR
	static wxString Encrypt( wxString s );

	// returns the name of the help file
	static wxString GetHelpFileName();

	// copies that data contained in oldDB into the empy database newDB, converting to UTF8 unicode
	// used to convert old databases to the new UTF8 format
	static void ConvertDbToUnicode( wxString oldDB, wxString newDB );

	// return true if the specified file is a symlink
	static bool FileIsLink( wxString fileName );

	// return an enlarged version of a bitmap
	// w and h are the dimensions of the new returned
	static wxBitmap EnlargeBitmap( wxBitmap bmpIn, int w, int h );

	// doubles single-quote characters in a string, used to create SQL statements
	static wxString ExpandSingleQuotes( wxString txt );

	// convert a time in seconds to a string with hours, minutes and seconds
	static wxString ConvertSecondsToTimeString( int seconds );

    // return an icon to be used with the tree and list pane
    // looks for an icon returned from the art provider, if not found uses a stock one
    // size is the requested icon size in physical pixels (use FromDIP() to get
    // it); wxDefaultSize asks the art provider for its default size
    static wxIcon GetIconForPane( const char *xpm[], const wxArtID &id, const wxSize& size = wxDefaultSize );
    // PNG variant: the artwork is embedded as 16/24/32px PNGs; the smallest
    // source not smaller than the target size is scaled to it (any parameter
    // may be NULL; falls back to the art provider like the XPM variant)
    static wxIcon GetIconForPane( const unsigned char *png16, size_t png16Size,
                                  const unsigned char *png24, size_t png24Size,
                                  const unsigned char *png32, size_t png32Size,
                                  const wxArtID &id, const wxSize& size = wxDefaultSize );
    // folder icons: composed at runtime from line/fill alpha masks so the
    // user can choose the folder color (fill = color, line = darker color)
    static wxIcon GetFolderIconForPane( const wxArtID &id, const wxSize& size, const wxColour& color );
    // the folder icon color as stored in the configuration (reads
    // HKCU\Software\VVV\VVV/Settings/FolderColor; default = Explorer amber)
    static wxColour FolderIconColorFromConfig();

    // applies the appearance setting (0 = system, 1 = light, 2 = dark) to the
    // application; a no-op on wxWidgets versions without wxApp::SetAppearance
    static void ApplyAppearance( int appearance );

    // color used to highlight virtual items (entries without a physical
    // counterpart): blue, or a lighter blue in dark mode
    static wxColour VirtualItemColour();

    // recolors the monochrome (gray-scale) pixels of the artwork to target,
    // keeping the alpha channel and colored pixels; used by
    // AdaptImageToAppearance() and by the tests
    static void RecolorMonochromePixels( wxImage& img, const wxColour& target );

    // in dark mode the embedded artwork is dark gray on a dark background:
    // turns the monochrome pixels into the theme text color, keeping the alpha
    // channel and any colored artwork (e.g. the blue catalog icon)
    static void AdaptImageToAppearance( wxImage& img );

    // add thousands separators to the input string that must reperesente an integer number
    static wxString AddThousandsSeparators( const wxString &s );

    // prepares an image that still has the 1-bit mask of XPM artwork for
    // high-quality rescaling: the mask is converted into a real alpha channel
    // and the colours of opaque pixels are copied into the transparent ones so
    // that scaling blends real colours at the edges instead of darkening them
    static void PrepareImageForRescale( wxImage &img );

private:
	// name of the current application
	static wxString applicationName;

	// current application version
	static wxString applicationVersion;

	// the current version of the application expects this database version
	static int expectedDatabaseVersion;

	// the the first version of the database that supported unicode UTF8 data: passage to this version requires copying old data to a new database
	static int firstUnicodeDatabaseVersion;

	// name of the database that contains the database changes from version to version
	static wxString strucUpdateDbName;

	// true when the program runs a command-line update
	static bool commandLineMode;

    // set the thousands separators
    static void SetThousandsSeparators();
    // contains the thousands separator: changes from country to country
    static wxChar m_thousandsSeparator;

};



#endif
