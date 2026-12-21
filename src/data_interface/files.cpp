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

#include "files.h"

CFiles::CFiles(void) {
	FileName = wxEmptyString;
	FileExt = wxEmptyString;
	FileDescription = wxEmptyString;
	HasAudioMetadata = false;
	QueryAudioMetadata = false;
}

CFiles::~CFiles(void) {
}

void CFiles::DBStartQueryListFiles( int64_t PathID ) {
	QueryAudioMetadata = false;
	wxString sql = wxT("SELECT * FROM FILES WHERE PATH_ID = ") + CUtils::long2string(PathID) + wxT(" ORDER BY FILE_NAME");
	DBStartMultiRowQuery( sql, true );
}

void CFiles::DBStartQueryListFilesForUpdate( int64_t PathID ) {
	QueryAudioMetadata = true;
	wxString sql = wxT("SELECT F.*, M.FILE_ID AS AUDIO_METADATA_FILE_ID FROM FILES F LEFT JOIN FILES_AUDIO_METADATA M ON M.FILE_ID = F.FILE_ID WHERE F.PATH_ID = ") +
		CUtils::long2string(PathID) + wxT(" ORDER BY F.FILE_NAME");
	DBStartMultiRowQuery( sql, true );
}

void CFiles::DBStartSearchVolumeFilesSQL( CNullableLong volumeID, const wxString& wh )
{
	QueryAudioMetadata = false;
	wxString sql;

	if( volumeID.IsNull() ) {
		// all volumes
		sql = wxT("SELECT * FROM FILES WHERE ") + wh;
	}
	else {
		sql = wxT("SELECT FILES.* FROM FILES INNER JOIN PATHS on FILES.PATH_ID = PATHS.PATH_ID WHERE PATHS.VOLUME_ID = ") + CUtils::long2string(volumeID) + wxT(" AND ") + wh;
	}

	DBStartMultiRowQuery( sql, true );
}

void CFiles::DBStartSearchFolderFilesSQL( int64_t folderID, const wxString& wh  )
{
	QueryAudioMetadata = false;
	wxString sql;

	sql = wxT("SELECT * FROM FILES WHERE PATH_ID = ") + CUtils::long2string(folderID) + wxT(" AND ") + wh;

	DBStartMultiRowQuery( sql, true );
}

void CFiles::UpdateDescription( int64_t FileID, const wxString& descr ) {

	CBaseDB::GetDatabase()->EnsureWritable();
	switch( DatabaseType ) {
		case dbtFirebird:
			FB_UpdateDescription( FileID, descr );
			break;
	}
}

void CFiles::UpdateDateSize( int64_t FileID, const wxDateTime& fdt, const wxLongLong& fs ) {

	CBaseDB::GetDatabase()->EnsureWritable();
	switch( DatabaseType ) {
		case dbtFirebird:
			FB_UpdateDateSize( FileID, fdt, fs );
			break;
	}
}

std::vector<wxString> CFiles::ListFolderExtensions( int64_t PathID )
{
	std::vector<wxString> retVal;
	switch( DatabaseType ) {
		case dbtFirebird:
			retVal = FB_ListFolderExtensions( PathID );
			break;
	}
	return retVal;
}

int64_t CFiles::GetPathID( int64_t FileID )
{
	int64_t retVal = -1;
	switch( DatabaseType ) {
		case dbtFirebird:
			retVal = FB_GetPathID( FileID );
			break;
	}

	return retVal;
}

