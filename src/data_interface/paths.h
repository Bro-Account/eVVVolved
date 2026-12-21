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

#ifndef __PATHS_H__
#define __PATHS_H__

#include <wx/string.h>
#include <map>

#include "base_rec.h"

using namespace std;

class CPaths : public CBaseRec
{
public:
	CPaths(void);
	CPaths( int64_t pathID );	// creates an object reading the database with the supplied primary key
	~CPaths(void);
	
	// data members ----------------------------
	wxString PathName;
	CNullableLong PathID;
	CNullableLong VolumeID;
	CNullableLong FatherID;
	wxString PathDescription;

	// methods -----------------------------------

	// starts a multirow query that returns all the paths with a given VolumeID and FatherID (nullable)
	void DBStartQueryListPaths( int64_t VolumeID, CNullableLong FatherID );

	// returns the full path
	static wxString GetFullPath( int64_t PathID );

	// updates the decription
	static void UpdateDescription( int64_t PathID, const wxString& descr );

    // compute the size of a path and its subfolders; if nFiles or nFolders
    // are not NULL they receive the number of files and folders in the subtree
    static wxLongLong GetFullSize( int64_t PathID, long* nFiles = NULL, long* nFolders = NULL );

    // compute the sizes of all direct subfolders of FatherID in one query
    // (key: path id of the subfolder)
    static void GetChildrenFullSizes( int64_t FatherID, std::map<int64_t, wxLongLong>& sizes );


protected:

	// Firebird implementation of the database methods
	void FB_DbInsert(void);
	void FB_DbUpdate(void);
	void FB_DbDelete(void);
	void FB_FetchRow(void);

	static wxString FB_GetFullPath( int64_t PathID );
	static void FB_UpdateDescription( int64_t PathID, const wxString& descr );
    static wxLongLong FB_GetFullSize( int64_t PathID, long* nFiles, long* nFolders );
    static void FB_GetChildrenFullSizes( int64_t FatherID, std::map<int64_t, wxLongLong>& sizes );

};


#endif
