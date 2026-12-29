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

#ifndef __WXMSW__
#include<errno.h>
#endif

#include "utils.h"
#include <wx/stdpaths.h>
#include <wx/filename.h>
#include <wx/filefn.h>
#include <wx/mstream.h>
#include <wx/config.h>
#include <wx/longlong.h>
#include <wx/app.h>
#include <wx/settings.h>
#ifdef __WXMSW__
#include "wx/msw/wrapwin.h"
#endif

// the folder line/fill masks live here (see GetFolderIconForPane)
#include "graphics2/tree_png.inc"
#include <vector>
#include <iostream>

wxString CUtils::applicationName = wxT("eVVVolved");
wxString CUtils::applicationVersion = wxT("2.1.0.0");
int CUtils::expectedDatabaseVersion = 25;
int CUtils::firstUnicodeDatabaseVersion = 14;
wxString CUtils::strucUpdateDbName = wxT("vvv-struct-update.fdb");
bool CUtils::commandLineMode = false;

// will be changed to the correct value by the first function call
wxChar CUtils::m_thousandsSeparator = 'x';

//-----------------------------------------------------------------------------
//! converts wxString to std::string
std::string CUtils::wx2std(const wxString& input, wxMBConv* conv)
{
    if (input.empty())
        return "";
    if (!conv)
        conv = wxConvCurrent;
    const wxWX2MBbuf buf(input.mb_str(*conv));
    // conversion may fail and return 0, which isn't a safe value to pass 
    // to std:string constructor
    if (!buf)
        return "";
    return std::string(buf);
}
//-----------------------------------------------------------------------------
//! converts std:string to wxString
wxString CUtils::std2wx(const std::string& input, wxMBConv* conv)
{
    if (input.empty())
        return wxEmptyString;
    if (!conv)
        conv = wxConvCurrent;
    return wxString(input.c_str(), *conv);
}


// string conversion for database access
// the database uses UTF8 encoding
std::string CUtils::DBwx2std( const wxString& input ) {
	std::string s = wx2std( input, &wxConvUTF8 );
	return wx2std( input, &wxConvUTF8 );
}
wxString CUtils::DBstd2wx( const std::string& input ) {
	return std2wx( input, &wxConvUTF8 );
}


wxString CUtils::UTF162wx( const char *strUTF16 ) {
	wxString retVal;
#if SIZEOF_WCHAR_T == 2
	wxString s( (wxChar*) strUTF16 );
	retVal = s;
#else
	wxMBConvUTF16 converter ;
	wchar_t *uniChars = new wchar_t[1024];
	int n = converter.MB2WC( uniChars, (const char *) strUTF16, 1000 );
	wxString s( (wxChar*) uniChars );
	retVal = s;
	delete []uniChars;
#endif
	return retVal;
}


void CUtils::MsgErr( wxString errMsg ){
	if( commandLineMode ) {
		MsgStderr( errMsg );
		return;
	}
	wxMessageDialog dialog( NULL, errMsg, applicationName, wxOK|wxICON_ERROR );
	dialog.ShowModal();
}

void CUtils::SetCommandLineMode( bool on ){
	commandLineMode = on;
}

bool CUtils::IsCommandLineMode(){
	return commandLineMode;
}

#ifdef __WXMSW__
// writes a line to the console as Unicode, independent of the console code
// page, and as UTF-8 bytes when the handle is redirected to a file or pipe
static void WriteConsoleText( DWORD stdHandle, const wxString& text, bool newline ) {
	HANDLE handle = GetStdHandle( stdHandle );
	if( handle == NULL || handle == INVALID_HANDLE_VALUE )
		return;
	DWORD mode = 0;
	if( GetConsoleMode( handle, &mode ) ) {
		wxString output = text;
		if( newline )
			output += wxT("\n");
		// the console API writes lines with CR LF; the strings here use LF
		wxString normalized;
		normalized.reserve( output.length() + 8 );
		for( size_t i = 0; i < output.length(); i++ ) {
			const wxUniChar c = output[i];
			if( c == '\n' && ( i == 0 || output[i - 1] != '\r' ) )
				normalized += wxT("\r\n");
			else
				normalized += c;
		}
		const wchar_t* ptr = normalized.wc_str();
		size_t remaining = normalized.length();
		while( remaining > 0 ) {
			DWORD written = 0;
			DWORD chunk = (DWORD) ( remaining > 4096 ? 4096 : remaining );
			if( !WriteConsoleW( handle, ptr, chunk, &written, NULL ) || written == 0 )
				break;
			ptr += written;
			remaining -= written;
		}
		return;
	}
	std::string bytes = CUtils::wx2std( text, &wxConvUTF8 );
	if( newline )
		bytes += "\n";
	DWORD written = 0;
	WriteFile( handle, bytes.data(), (DWORD) bytes.size(), &written, NULL );
}
#endif

void CUtils::MsgStderr( wxString errMsg ){
	// This is only used by the command-line paths. On Windows the program is a
	// GUI subsystem executable, so a message dialog would be invisible when the
	// update is started from a script: always write to stderr instead.
	// redirected output is read as UTF-8 by scripts, so the bytes are UTF-8
#ifdef __WXMSW__
	WriteConsoleText( STD_ERROR_HANDLE, errMsg, true );
#else
	std::cerr << wx2std( errMsg, &wxConvUTF8 ) << "\n";
	std::cerr.flush();
#endif
}

void CUtils::MsgStdout( wxString msg ){
#ifdef __WXMSW__
	WriteConsoleText( STD_OUTPUT_HANDLE, msg, true );
#else
	std::cout << wx2std( msg, &wxConvUTF8 ) << "\n";
	std::cout.flush();
#endif
}

void CUtils::NormalizeRestoredFileName( wxString databaseFile ) {
#ifdef __WXMSW__
	wxFileName fn( databaseFile );
	wxString name = fn.GetFullName();
	wxString path = fn.GetPath( wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR );
	wxString ucDatabaseFile = path + name.Upper();
	wxString tmpDatabaseFile = ucDatabaseFile + wxT("$$tmp$$");
	if( wxFileExists( tmpDatabaseFile ) )
		wxRemoveFile( tmpDatabaseFile );
	wxRenameFile( ucDatabaseFile, tmpDatabaseFile, false );
	wxRenameFile( tmpDatabaseFile, databaseFile, false );
#else
	( void ) databaseFile;
#endif
}

void CUtils::MsgInfo( wxString infoMsg ){
	wxMessageDialog dialog( NULL, infoMsg, applicationName, wxOK|wxICON_INFORMATION );
	dialog.ShowModal();
}

bool CUtils::MsgAskNo( wxString msg ){
	wxMessageDialog dialog( NULL, msg, applicationName, wxYES_NO|wxNO_DEFAULT|wxICON_EXCLAMATION );
	return dialog.ShowModal() == wxID_YES;
}

bool CUtils::MsgAskYes( wxString msg ){
	wxMessageDialog dialog( NULL, msg, applicationName, wxYES_NO|wxYES_DEFAULT|wxICON_EXCLAMATION );
	return dialog.ShowModal() == wxID_YES;
}

wxString CUtils::HumanReadableFileSize( wxLongLong size ) {
	// Binary multiples (IEC units): 1 KiB = 1024 bytes, 1 MiB = 1024 KiB...
	// The suffixes make the 1024-based divisor explicit, since "MB" means
	// 1,000,000 bytes. The value keeps one decimal so that large sizes remain
	// readable (e.g. "56.9 GiB" instead of "58,311 MiB").
	static const wxChar* const units[] = { wxT("KiB"), wxT("MiB"), wxT("GiB"), wxT("TiB"), wxT("PiB") };
	const int lastUnit = (int) ( sizeof(units) / sizeof(units[0]) ) - 1;

	if( size < 1024 )
		return AddThousandsSeparators( size.ToString() ) + wxT(" B");

	double value = (double) size.GetValue();
	int unit = -1;
	while( value >= 1024.0 && unit < lastUnit ) {
		value /= 1024.0;
		unit++;
	}
	// rounding to one decimal can push the value over the next unit, which
	// would print "1024.0 MiB" instead of "1.0 GiB"
	while( value >= 1023.95 && unit < lastUnit ) {
		value /= 1024.0;
		unit++;
	}

	return wxString::Format( wxT("%.1f"), value ) + wxT(" ") + units[unit];
}


wxString CUtils::GetApplicationName(void) {
	return applicationName;
}

wxString CUtils::GetApplicationVersion(void) {
	return applicationVersion;
}

int CUtils::GetExpectedDatabaseVersion(void) {
	return expectedDatabaseVersion;
}

int CUtils::GetFirstUnicodeDatabaseVersion(void) {
	return firstUnicodeDatabaseVersion;
}

// folder of the files shipped with the program (VVV.fbk, vvv-struct-update.fdb, help):
// Contents/Resources in the macOS bundle (codesign does not allow data files in Contents/MacOS), else the exe folder
wxString CUtils::GetDataFilesPath(void) {
#ifdef __WXMAC__
	return wxStandardPaths::Get().GetResourcesDir();
#else
	wxFileName fn( wxStandardPaths::Get().GetExecutablePath() );
	return fn.GetPath();
#endif
}

wxString CUtils::GetStructUpdateDbName(void) {
	wxFileName fn( GetDataFilesPath(), strucUpdateDbName );
	wxString fullName = fn.GetFullPath();
	return fullName;
}


// converts a long to a string
wxString CUtils::long2string( int64_t val ) {
	return wxLongLong( val ).ToString();
}



wxString CUtils::Encrypt( wxString s ) {
	wxString key = "w2m5t7i0g4ndnra5s4lfdpvlyrepfjemwksdjfrpwuanrtogbjentruglk60947235128";
	wxString sout( ' ', s.Len() );
	size_t k;

	for( k = 0; k < s.Len(); k++ ) {
		char ch = static_cast<char>(s[k]) ^ static_cast<char>(key[k % key.Len()]);
		sout[k] = ch;
	}

	return sout;
}

wxString CUtils::GetHelpFileName(void) {
	wxFileName fn( GetDataFilesPath(), wxT("vvv") );
	wxString fullName = fn.GetFullPath();
	return fullName;
}

bool CUtils::FileIsLink( wxString fileName ) {
#ifdef __WXMSW__
	// Windows does not have symlinks
	return false;
#else
	wxStructStat buf;

	// remove trailing path separator if any
	wxString sep( wxFileName::GetPathSeparator() );
	if( fileName.EndsWith(sep) ) {
		fileName = fileName.Left( fileName.Len() - 1 );
	}

	if( wxLstat(fileName, &buf) == 0 ) {
		bool r = S_ISLNK(buf.st_mode);
		return r;
	}
	else
		return false;
#endif
}

wxBitmap CUtils::EnlargeBitmap( wxBitmap bmpIn, int w, int h )
{
	wxImage img = bmpIn.ConvertToImage();
	int wOrg = img.GetWidth();
	int hOrg = img.GetHeight();

	wxASSERT( w > wOrg );
	wxASSERT( h > hOrg );

	wxSize size( w, h );
	wxPoint pos( (w - wOrg)/2, (h - hOrg)/2 );	// center original bitmap in the new image
	img.Resize( size, pos );
	return wxBitmap( img );
}

wxString CUtils::ExpandSingleQuotes( wxString txt ) {
	// doubles single-quote characters in a string, used to create SQL statements

	txt.Replace( wxT("'"), wxT("''"), true );
	return txt;
}

wxString CUtils::ConvertSecondsToTimeString( int seconds )
{
	int h, m, s;
	h = m = 0;
	s = seconds;
	while( s >= 60 ) {
		s -= 60;
		m++;
	}
	while( m >= 60 ) {
		m -= 60;
		h++;
	}
	// format manually: wxDateTime cannot represent 24 hours or more (the
	// hour field wraps/asserts), and audio books can be that long
	if( h > 0 )
		return wxString::Format( wxT("%02d:%02d:%02d"), h, m, s );
	return wxString::Format( wxT("%02d:%02d"), m, s );
}

void CUtils::PrepareImageForRescale( wxImage &img )
{
	if( !img.IsOk() || !img.HasMask() )
		return;

	const unsigned char mr = img.GetMaskRed();
	const unsigned char mg = img.GetMaskGreen();
	const unsigned char mb = img.GetMaskBlue();

	const int w = img.GetWidth();
	const int h = img.GetHeight();
	const int n = w * h;

	unsigned char* data = (unsigned char*) malloc( n * 3 );
	unsigned char* alpha = (unsigned char*) malloc( n );
	if( data == NULL || alpha == NULL ) {
		free( data );
		free( alpha );
		return;
	}
	memcpy( data, img.GetData(), n * 3 );

	std::vector<bool> filled( n, false );
	for( int i = 0; i < n; i++ ) {
		if( data[3*i] == mr && data[3*i+1] == mg && data[3*i+2] == mb ) {
			// masked pixel: fully transparent, its RGB value is meaningless
			alpha[i] = wxIMAGE_ALPHA_TRANSPARENT;
		}
		else {
			alpha[i] = wxIMAGE_ALPHA_OPAQUE;
			filled[i] = true;
		}
	}

	// copy the icon colours into the transparent pixels, spreading them out
	// from the neighborhood of the opaque ones, so that smooth rescaling
	// blends real colours at the icon edges instead of the (often dark) mask
	// colour, which made the scaled icons show black fringes
	bool done = false;
	for( int pass = 0; pass < 6 && !done; pass++ ) {
		done = true;
		for( int y = 0; y < h; y++ ) {
			for( int x = 0; x < w; x++ ) {
				const int i = y * w + x;
				if( filled[i] )
					continue;
				int rr = 0, gg = 0, bb = 0, cnt = 0;
				for( int dy = -1; dy <= 1; dy++ ) {
					for( int dx = -1; dx <= 1; dx++ ) {
						if( (dx == 0 && dy == 0) || (dy < 0 && y == 0) ||
							(dy > 0 && y == h - 1) || (dx < 0 && x == 0) ||
							(dx > 0 && x == w - 1) )
							continue;
						const int j = (y + dy) * w + (x + dx);
						if( !filled[j] )
							continue;
						rr += data[3*j];
						gg += data[3*j+1];
						bb += data[3*j+2];
						cnt++;
					}
				}
				if( cnt > 0 ) {
					data[3*i] = (unsigned char)(rr / cnt);
					data[3*i+1] = (unsigned char)(gg / cnt);
					data[3*i+2] = (unsigned char)(bb / cnt);
					filled[i] = true;
					done = false;
				}
			}
		}
	}

	img.SetMask( false );
	img.SetData( data );
	img.SetAlpha( alpha );
}

wxIcon CUtils::GetIconForPane( const char *xpm[], const wxArtID &id, const wxSize& size )
{
    wxIcon r;
#ifdef __WXMSW__
    // Prefer the application's own artwork (see GetBitmapForToolbar).
    if( xpm != NULL ) {
        wxIcon ico( xpm );
        if( ico.IsOk() )
            r = ico;
    }
#endif
    if( !r.IsOk() ) {
        wxIcon icoProv = wxArtProvider::GetIcon( id, wxART_OTHER, size );
        if( icoProv.IsOk() ) {
            r = icoProv;
        }
    }
    if( !r.IsOk() && xpm != NULL ) {
        wxIcon ico( xpm );
        r = ico;
    }

    // The art provider may ignore the requested size and the XPM fallbacks are
    // always 16x16, so scale the icon to the DPI-dependent size ourselves.
    if( r.IsOk() && size != wxDefaultSize &&
        (r.GetWidth() != size.x || r.GetHeight() != size.y) ) {
        wxBitmap bmp( r );
        wxImage img = bmp.ConvertToImage();
        if( img.IsOk() ) {
            CUtils::PrepareImageForRescale( img );
            img.Rescale( size.x, size.y, wxIMAGE_QUALITY_HIGH );
            wxIcon scaled;
            scaled.CopyFromBitmap( wxBitmap( img ) );
            if( scaled.IsOk() )
                r = scaled;
        }
    }
    return r;
}

wxIcon CUtils::GetIconForPane( const unsigned char *png16, size_t png16Size,
                               const unsigned char *png24, size_t png24Size,
                               const unsigned char *png32, size_t png32Size,
                               const wxArtID &id, const wxSize& size )
{
    wxIcon r;

    // picks the artwork with the next size for the requested size, like the
    // toolbar bitmaps: 16px at 100% DPI, 24px at 150%, 32px for higher steps
    const unsigned char *data = NULL;
    size_t dataSize = 0;
    if( size != wxDefaultSize ) {
        const int need = size.x > size.y ? size.x : size.y;
        if( need > 24 && png32 != NULL ) { data = png32; dataSize = png32Size; }
        else if( need > 16 && png24 != NULL ) { data = png24; dataSize = png24Size; }
        else if( png16 != NULL ) { data = png16; dataSize = png16Size; }
    }

    if( data != NULL ) {
        wxMemoryInputStream stream( data, dataSize );
        wxImage img( stream, wxBITMAP_TYPE_PNG );
        if( img.IsOk() ) {
            CUtils::AdaptImageToAppearance( img );
            // same scaling treatment as the XPM variant: real alpha, then
            // high-quality rescale to the DPI-dependent image-list size
            CUtils::PrepareImageForRescale( img );
            if( size != wxDefaultSize &&
                (img.GetWidth() != size.x || img.GetHeight() != size.y) )
                img.Rescale( size.x, size.y, wxIMAGE_QUALITY_HIGH );
            r.CopyFromBitmap( wxBitmap( img ) );
        }
    }

    // fall back to the standard art provider when the artwork cannot be used
    if( !r.IsOk() ) {
        wxIcon icoProv = wxArtProvider::GetIcon( id, wxART_OTHER, size );
        if( icoProv.IsOk() )
            r = icoProv;
    }
    return r;
}

// composes a folder icon from line/fill alpha masks with the given color:
// fill = the color itself, line = a darkened version (File Explorer style);
// scales the result to the DPI-dependent image-list size
wxIcon CUtils::GetFolderIconForPane( const wxArtID &id, const wxSize& size, const wxColour& color )
{
    wxIcon r;

    // picks the artwork with the next size for the requested size, like the
    // toolbar bitmaps: 16px at 100% DPI, 24px at 150%, 32px for higher steps
    const int need = size != wxDefaultSize ? (size.x > size.y ? size.x : size.y) : 16;
    const bool opened = (id == wxART_FOLDER_OPEN);
    const unsigned char *lineData, *fillData;
    size_t lineSize, fillSize;
    if( need > 24 ) {
        lineData = opened ? folder_opened_line_32_png : folder_closed_line_32_png; lineSize = opened ? sizeof(folder_opened_line_32_png) : sizeof(folder_closed_line_32_png);
        fillData = opened ? folder_opened_fill_32_png : folder_closed_fill_32_png; fillSize = opened ? sizeof(folder_opened_fill_32_png) : sizeof(folder_closed_fill_32_png);
    } else if( need > 16 ) {
        lineData = opened ? folder_opened_line_24_png : folder_closed_line_24_png; lineSize = opened ? sizeof(folder_opened_line_24_png) : sizeof(folder_closed_line_24_png);
        fillData = opened ? folder_opened_fill_24_png : folder_closed_fill_24_png; fillSize = opened ? sizeof(folder_opened_fill_24_png) : sizeof(folder_closed_fill_24_png);
    } else {
        lineData = opened ? folder_opened_line_16_png : folder_closed_line_16_png; lineSize = opened ? sizeof(folder_opened_line_16_png) : sizeof(folder_closed_line_16_png);
        fillData = opened ? folder_opened_fill_16_png : folder_closed_fill_16_png; fillSize = opened ? sizeof(folder_opened_fill_16_png) : sizeof(folder_closed_fill_16_png);
    }
    wxMemoryInputStream lineStream( lineData, lineSize ), fillStream( fillData, fillSize );
    wxImage lineImg( lineStream, wxBITMAP_TYPE_PNG );
    wxImage fillImg( fillStream, wxBITMAP_TYPE_PNG );

    wxColour lineColor = color.ChangeLightness( 62 );
    if( lineImg.IsOk() && fillImg.IsOk() &&
        lineImg.GetWidth() == fillImg.GetWidth() && lineImg.GetHeight() == fillImg.GetHeight() ) {
        if( !lineImg.HasAlpha() ) lineImg.InitAlpha();
        if( !fillImg.HasAlpha() ) fillImg.InitAlpha();
        const int w = lineImg.GetWidth(), h = lineImg.GetHeight();
        wxImage out( w, h );
        out.InitAlpha();
        // InitAlpha() initializes to fully opaque: our compose loop only touches
        // pixels with content, so start with fully transparent pixels instead
        memset( out.GetAlpha(), 0, w * h );
        const unsigned char *ln = lineImg.GetData(), *fa = fillImg.GetData();
        const unsigned char *la = lineImg.GetAlpha(), *faa = fillImg.GetAlpha();
        unsigned char *o = out.GetData(), *oa = out.GetAlpha();
        for( int i = 0; i < w * h; i++ ) {
            const float aLine = la[i] / 255.0f;
            const float aFill = faa[i] / 255.0f;
            const float aOut = aLine + aFill * ( 1.0f - aLine );
            if( aOut > 0.0f ) {
                o[3*i]   = (unsigned char) wxRound( ( aLine * lineColor.Red()   + aFill * (1.0f - aLine) * color.Red() )   / aOut );
                o[3*i+1] = (unsigned char) wxRound( ( aLine * lineColor.Green() + aFill * (1.0f - aLine) * color.Green() ) / aOut );
                o[3*i+2] = (unsigned char) wxRound( ( aLine * lineColor.Blue()  + aFill * (1.0f - aLine) * color.Blue() )  / aOut );
                oa[i] = (unsigned char) wxRound( aOut * 255.0f );
            }
        }
        if( size != wxDefaultSize &&
            ( out.GetWidth() != size.x || out.GetHeight() != size.y ) )
            out.Rescale( size.x, size.y, wxIMAGE_QUALITY_HIGH );
        r.CopyFromBitmap( wxBitmap( out ) );
    }

    if( !r.IsOk() ) {
        wxIcon icoProv = wxArtProvider::GetIcon( id, wxART_OTHER, size );
        if( icoProv.IsOk() )
            r = icoProv;
    }
    return r;
}

wxColour CUtils::FolderIconColorFromConfig()
{
    wxColour c( FOLDER_COLOR_DEFAULT );	// Explorer amber
    wxConfigBase *conf = wxConfigBase::Get();
    if( conf != NULL ) {
        conf->SetPath( wxT("/Settings") );
        wxString s;
        if( conf->Read( wxT("FolderColor"), &s ) && !s.empty() ) {
            wxColour fromConfig( s );
            if( fromConfig.IsOk() )
                c = fromConfig;
        }
    }
    return c;
}

void CUtils::ApplyAppearance( int appearance )
{
#if wxCHECK_VERSION(3, 3, 0)
    static const wxApp::Appearance values[] = { wxApp::Appearance::System, wxApp::Appearance::Light, wxApp::Appearance::Dark };
    if( appearance >= 0 && appearance < 3 )
        wxTheApp->SetAppearance( values[appearance] );
#else
    wxUnusedVar( appearance );
#endif
}

wxColour CUtils::VirtualItemColour()
{
    // pure blue is unreadable on a dark background. Written as an explicit
    // check: older wxGTK 3.2 releases have no SelectLightDark().
    if( wxSystemSettings::GetAppearance().IsDark() )
        return wxColour( 0x66, 0x99, 0xFF );
    return *wxBLUE;
}

void CUtils::RecolorMonochromePixels( wxImage& img, const wxColour& target )
{
    if( !img.IsOk() )
        return;

    if( !img.HasAlpha() )
        img.InitAlpha();

    unsigned char *data = img.GetData();
    const unsigned char *alpha = img.GetAlpha();
    const int n = img.GetWidth() * img.GetHeight();
    for( int i = 0; i < n; i++ ) {
        if( alpha[i] == 0 ) continue;
        const int r = data[3*i], g = data[3*i+1], b = data[3*i+2];
        const int maxc = wxMax( r, wxMax( g, b ) );
        const int minc = wxMin( r, wxMin( g, b ) );
        if( maxc - minc <= 32 ) {	// monochrome artwork, not a colored icon
            data[3*i]   = target.Red();
            data[3*i+1] = target.Green();
            data[3*i+2] = target.Blue();
        }
    }
}

void CUtils::AdaptImageToAppearance( wxImage& img )
{
    if( !img.IsOk() || !wxSystemSettings::GetAppearance().IsDark() )
        return;

    wxColour target = wxSystemSettings::GetColour( wxSYS_COLOUR_WINDOWTEXT );
    // the system color is mapped by wx in dark mode, but stay safe if it is
    // not: dark artwork on a dark background would be invisible again
    if( target.Red() + target.Green() + target.Blue() < 384 )
        target = wxColour( 0xE6, 0xE6, 0xE6 );

    RecolorMonochromePixels( img, target );
}

void CUtils::SetThousandsSeparators()
{
    if( m_thousandsSeparator == 'x' )
    {
        // discover the right decimal separator for this computer's settings
        wxChar m_decimalSeparator;
        wxString stmp = wxString::Format( wxT("%.1f"), 1.2 );
        m_decimalSeparator = stmp[1];
        // set the thousands separator (hope this way is right)
        if( m_decimalSeparator == '.' )
            m_thousandsSeparator = ',';
        else
            m_thousandsSeparator = '.';
    }
}

wxString CUtils::AddThousandsSeparators( const wxString &s )
{
    SetThousandsSeparators();

    wxString intPart = s;
    int n3 = 0;
    wxString intPartNew = wxEmptyString;
    int minIdx = 0;
    if( intPart[0] == '-' ) minIdx = 1;
    for( int k = intPart.Len() - 1; k >= minIdx; k-- )
    {
        intPartNew = intPart[k] + intPartNew;
        n3++;
        if( n3 == 3 )
        {
            if( k > minIdx )
                intPartNew = m_thousandsSeparator + intPartNew;
            n3 = 0;
        }
    }
    if( minIdx == 1 ) intPartNew = intPart[0] + intPartNew;

    return intPartNew;
}


