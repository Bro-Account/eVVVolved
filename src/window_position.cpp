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

#include <wx/gdicmn.h>
#include <wx/display.h>
#include <wx/math.h>
#include "window_position.h"
#include "utils.h"

void CWindowPosition::SavePosition( void ) {

	wxASSERT( window != NULL );

	wxConfigBase *pConfig = wxConfigBase::Get();
	if ( pConfig == NULL )
		return;

	int x, y, w, h;
	window->GetClientSize(&w, &h);
	window->GetPosition(&x, &y);
	wxString path = wxT("/WindowsLayout/" + CUtils::long2string(window->GetId()));
	pConfig->SetPath( path );
	// the layout values are physical pixels: remember the display scaling they
	// were measured at, so a restore at a different scaling converts the size
	// (the same scheme the main frame uses)
	pConfig->Write(wxT("Dpi"), window->GetDPIScaleFactor());
	pConfig->Write(wxT("x"), (long) x);
	pConfig->Write(wxT("y"), (long) y);
	pConfig->Write(wxT("w"), (long) w);
	pConfig->Write(wxT("h"), (long) h);
}


void CWindowPosition::RestorePosition( void ) {

	wxASSERT( window != NULL );

	wxConfigBase *pConfig = wxConfigBase::Get();
	if ( pConfig == NULL )
		return;

	wxString path = wxT("/WindowsLayout/" + CUtils::long2string(window->GetId()));
	pConfig->SetPath( path );

	int x = pConfig->Read(wxT("x"), -1),
		y = pConfig->Read(wxT("y"), -1),
		w = pConfig->Read(wxT("w"), -1),
		h = pConfig->Read(wxT("h"), -1);
	
	if( x == -1 || y == -1 || w == -1 || h == -1 ) return;

	// the size was stored in physical pixels at the display scaling recorded
	// in the "Dpi" value; legacy configurations have no value and are assumed
	// to have been saved at 96 DPI. The position is not scaled: it is already
	// a physical coordinate of the desktop. (The main frame does the same.)
	const double currentDpi = window->GetDPIScaleFactor();
	double savedDpi = pConfig->ReadDouble(wxT("Dpi"), 1.0);
	if( savedDpi <= 0.0 )
		savedDpi = 1.0;
	const double layoutScale = currentDpi / savedDpi;
	w = wxRound( w * layoutScale );
	h = wxRound( h * layoutScale );

	// check to see if the window is visible in the screen
	if( !CheckCoordinates(x, y, w, h) ) {
		return;
	}

	// move and resize the window
	window->Move(x, y);
	window->SetClientSize(w, h);
	window->GetPosition(&x, &y);

}

bool CWindowPosition::CheckCoordinates( int x, int y, int w, int h ) {
	if( w < 100 || h < 100 )
		return false;

	// Check against every display, not only the primary one: a window on a
	// monitor left of or above the primary has negative coordinates.
	const unsigned int nDisplays = wxDisplay::GetCount();
	std::vector<wxRect> displays;
	for( unsigned int i = 0; i < nDisplays; i++ )
		displays.push_back( wxDisplay( i ).GetClientArea() );
	return IsVisibleOnAnyDisplay( wxRect( x, y, w, h ), displays );
}

bool CWindowPosition::IsVisibleOnAnyDisplay( const wxRect& rect, const std::vector<wxRect>& displays ) {
	if( displays.empty() )
		return true;	// no display information: do not reject the position
	for( size_t i = 0; i < displays.size(); i++ ) {
		wxRect visible = rect.Intersect( displays[i] );
		if( visible.width >= 100 && visible.height >= 50 )
			return true;
	}
	return false;
}

