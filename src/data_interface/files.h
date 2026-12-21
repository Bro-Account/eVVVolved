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

#ifndef __FILES_H__
#define __FILES_H__

#include <wx/string.h>
#include <vector>
#include "wx/datetime.h"
#include "base_rec.h"

using namespace std;

class CFiles : public CBaseRec
{
public:
	CFiles(void);
	~CFiles(void);
	
	// data members ----------------------------
	wxString FileName;
	wxString FileExt;
	CNullableLong FileID;
	wxDateTime DateTime;
	wxLongLong FileSize;
	CNullableLong PathID;
	CNullableLong PathFileID;
	wxString FileDescription;
	bool HasAudioMetadata;	// true if FILES_AUDIO_METADATA has a row for this file

	// methods -----------------------------------

	// starts a multirow query that returns all the files from a given PathID
	void DBStartQueryListFiles( int64_t PathID );

	// same as above, also reports whether each file has an audio metadata row.
	// Used by volume updates so the check costs no extra query per folder.
	void DBStartQueryListFilesForUpdate( int64_t PathID );

	// true if this row represents a folder
	bool IsFolder(void) { return (!PathFileID.IsNull() || PathID.IsNull()); }

	// searches all the files of a given volume
	// if volumeID is null searches all the stored volumes
	// if useFileNameWildcards == true the file name contains wildcards, fileName wildcards must already be escaped
//	void DBStartSearchVolumeFiles( wxString fileName, bool useFileNameWildcards, wxString ext, wxString description, bool useDescriptionWildcards, CNullableLong volumeID );

	// searches all the files of a given volume
	// if volumeID is null searches all the stored volumes
	// receives as a parameter the WHERE clause used to select only some rows
	void DBStartSearchVolumeFilesSQL( CNullableLong volumeID, const wxString& wh );

	// searches all the files in a folder and its subfolders
//	void DBStartSearchFolderFiles( wxString fileName, bool useFileNameWildcards, wxString ext, wxString description, bool useDescriptionWildcards, int64_t folderID );

	// searches all the files in a folder and its subfolders
	// receives as a parameter the WHERE clause used to select only some rows
	void DBStartSearchFolderFilesSQL( int64_t folderID, const wxString& wh  );

	// updates the decription
	static void UpdateDescription( int64_t FileID, const wxString& descr );

	// updates file date and size
	static void UpdateDateSize( int64_t FileID, const wxDateTime& fdt, const wxLongLong& fs );

	// return the ID of the path containing the file
	static int64_t GetPathID( int64_t FileID );

	// return a vector containing all the extensions found in a folder
	static std::vector<wxString> ListFolderExtensions( int64_t PathID );

protected:

	// true while a query includes the AUDIO_METADATA_FILE_ID join column
	bool QueryAudioMetadata;

	// Firebird implementation of the database methods
	void FB_DbInsert(void);
	void FB_DbUpdate(void);
	void FB_DbDelete(void);
	void FB_FetchRow(void);

	static void FB_UpdateDescription( int64_t FileID, const wxString& descr );
	static void FB_UpdateDateSize( int64_t FileID, const wxDateTime& fdt, const wxLongLong& fs );
	static int64_t FB_GetPathID( int64_t FileID );
	static std::vector<wxString> FB_ListFolderExtensions( int64_t PathID );
};


#endif
