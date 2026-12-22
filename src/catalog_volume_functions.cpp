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

#include "catalog_volume_functions.h"

#include <wx/app.h>
#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/config.h>
#include <wx/dirdlg.h>
#include <wx/filefn.h>
#include <wx/utils.h>

#include "audio_metadata.h"
#include "data_interface/volumes.h"
#include "data_interface/paths.h"
#include "data_interface/files.h"
#include "data_interface/data_error.h"
#include "data_interface/files_audio_metadata.h"


namespace {
// Rolls the catalog transaction back when the operation throws, so a failed
// scan never leaves the connection inside a half-applied write transaction.
// The rollback itself is null-safe (see CFirebirdDB::TransactionRollback).
class CatalogTransactionGuard {
public:
	explicit CatalogTransactionGuard( CBaseDB* db ) : m_Db( db ), m_Committed( false ) {}
	~CatalogTransactionGuard() {
		if( !m_Committed ) {
			try { m_Db->TransactionRollback(); } catch( ... ) {}
		}
	}
	void Commit() { m_Db->TransactionCommit(); m_Committed = true; }
private:
	CBaseDB* m_Db;
	bool m_Committed;
};
}

// Records total and free space of the volume as a snapshot: the values are
// taken while cataloging/updating because the drive may be offline or have a
// different amount of free space when the catalog is browsed later.
static void SetVolumeSpaceSnapshot( CVolumes& vol, const wxString& volumePath )
{
	wxLongLong total, free;

	if( wxGetDiskSpace( volumePath, &total, &free ) && total.GetValue() > 0 && free.GetValue() >= 0 && free <= total ) {
		vol.TotalSpace = total;
		vol.FreeSpace = free;
	}
}

CCatalogVolumeFunctions::CCatalogVolumeFunctions( wxStaticText *statText, bool catalogAudioMetadata )
{
	this->statText = statText;
	m_CatalogAudioMetadata = catalogAudioMetadata;
	m_CancelRequested = false;
	nUpdatedFiles = nAddedFiles = nDeletedFiles = nDeletedFolders = nUnchangedFiles = 0;
}

CCatalogVolumeFunctions::~CCatalogVolumeFunctions(void)
{
}

int64_t CCatalogVolumeFunctions::CatalogVolume( wxString volumePath, wxString volumeName ) {

	if( !wxDirExists( volumePath ) )
		throw CDataErrorException( _("The volume path does not exists"), CDataErrorException::ecFileSystem );

	// cataloging writes to the catalog: switch it to read-write if needed
	CBaseDB* db = CBaseDB::GetDatabase();
	db->EnsureWritable();

	// starts a transaction
	db->TransactionStart();
	CatalogTransactionGuard transaction( db );

	wxFileName dirName( volumePath, wxEmptyString );

	// writes the volume row
	CVolumes vol;
	vol.VolumeName = volumeName;
    vol.PhysicalPath = volumePath;
    vol.CatalogDate = wxDateTime::Now();
    SetVolumeSpaceSnapshot( vol, volumePath );
	try {
		// this will throw a CDataErrorException::ecUnique exception if the volume name is already present
		// to be catched by the caller
		vol.DbInsert();
	}
	catch( CDataErrorException& e ) {
		if( e.GetErrorCause() == CDataErrorException::ecUnique ) {
			db->TransactionRollback();
			throw;
		}
		else
			throw;
	}

	nUpdatedFiles = nAddedFiles = nDeletedFiles = nDeletedFolders = nUnchangedFiles = 0;

	// catalogs the folders
	CNullableLong FatherID;
	FatherID.SetNull(true);
	CNullableLong nl;
	nl.SetNull(true);
#ifdef __WXMSW__
	CatalogUpdateSingleFolderWindows( db, volumePath, vol.VolumeID, nl, FatherID, NULL );
#else
	CatalogUpdateSingleFolder( db, volumePath, vol.VolumeID, nl, FatherID, NULL );
#endif

	// update the database statistics, useful after a massive change
	db->UpdateStatistics( CBaseDB::usPhysical );

	// commits the transaction
	transaction.Commit();

	return vol.VolumeID;
}


void CCatalogVolumeFunctions::CheckCancel() {
	if( m_CancelRequested )
		throw CCatalogCancelled();
}

void CCatalogVolumeFunctions::CatalogUpdateSingleFolder( CBaseDB* db, wxString path, int64_t VolumeID, CNullableLong PathID, CNullableLong& FatherID, CFiles* PathFile  ) {
	bool doUpdate = (!PathID.IsNull());	// true if we must update the folder, false if we must catalog it

	wxString fileName;

	// used when updating: it will contain the list of files or folders already stored in the database
	map<wxString, CFileData> folderFiles;
	map<wxString, CFileData>::iterator ffi;

	// shows the path in the dialog box
	if( statText != NULL ) {
		statText->SetLabel( path );
		wxTheApp->Yield();
	}
	CheckCancel();

	if( doUpdate ) {
		// fill the map object with the content of the current folder
		ReadFolderFilesFromDB( folderFiles, PathID );
	}
	else {
		// writes the path row
		PathID = WritePathRow( path, VolumeID, FatherID );
	}

	// adds the path id and stores the FILES info about this folder
	if( PathFile != NULL ) {
		PathFile->PathFileID = PathID;
		PathFile->DbInsert();
	}

	// reads all file names
	wxDir dir(path);
	// An unreadable folder must not be treated as empty: the deletion pass
	// below would remove all of its cataloged entries. Leave its stored
	// content untouched instead (a missing folder is already detected by its
	// parent's enumeration).
	if( !dir.IsOpened() )
		return;
	bool cont = dir.GetFirst(&fileName, wxT(""), wxDIR_FILES );
	while( cont ) {
		CheckCancel();

		// see if the file is already present
		// if we are cataloging the folder the map object is empty so we always add
		ffi = folderFiles.find( fileName );
		if( ffi == folderFiles.end() ) {
			// not found, add the file to the database
			AddFileToDB( path, fileName, PathID );
		}
		else {
			ffi->second.IsStillThere = true;
			// check if file date or size have changed
			wxFileName fn( path, fileName );
			wxDateTime fTime = fn.GetModificationTime();
			wxLongLong fSize;
			if( !CUtils::FileIsLink(fn.GetFullPath()) )
				fSize = fn.GetSize();
			else
				fSize = 0;
            bool toBeUpdated = (fSize != ffi->second.FileSize);
            if( !toBeUpdated && ffi->second.DateTime.IsValid() ) {
                toBeUpdated = !fTime.IsEqualUpTo(ffi->second.DateTime, wxTimeSpan::Seconds(10));
            }
			bool metadataUpdated = UpdateAudioMetadata( fn.GetFullPath(), fn.GetExt(),
				ffi->second.FileID, ffi->second.HasAudioMetadata, toBeUpdated );
			if( toBeUpdated ) {
				CFiles::UpdateDateSize( ffi->second.FileID, fTime, fSize );
				nUpdatedFiles++;
			}
			else if( metadataUpdated ) {
				nUpdatedFiles++;
			}
			else {
				nUnchangedFiles++;
			}
		}

		cont = dir.GetNext(&fileName);
	}

	// scan the map looking for files to be deleted
	ffi = folderFiles.begin();
	while( ffi != folderFiles.end() ) {
		CheckCancel();
		if( !ffi->second.IsStillThere && !ffi->second.IsFolder ) {
			// we need to delete this file
			CFiles file;
			file.FileID = ffi->second.FileID;
			file.DbDelete();
			nDeletedFiles++;
		}
		ffi++;
	}

	// now reads all the subfolders
	cont = dir.GetFirst(&fileName, wxT(""), wxDIR_DIRS );
	while( cont ) {
		// see if the folder is already present
		ffi = folderFiles.find( fileName );
		if( ffi == folderFiles.end() ) {
			// new folder, we add it to the DB
			AddFolderToDB( path, fileName, PathID, db, VolumeID );
		}		
		else {
			// the folder is already in the DB, scan it
			ffi->second.IsStillThere = true;
			wxFileName dirName( path, wxEmptyString );
			dirName.AppendDir( fileName );
			if( !CUtils::FileIsLink(dirName.GetFullPath()) ) {
				CatalogUpdateSingleFolder( db, dirName.GetPath(), VolumeID, ffi->second.PathFileID, PathID, NULL );
			}
		}

		cont = dir.GetNext(&fileName);
	}

	// scan the map looking for folders to be deleted
	ffi = folderFiles.begin();
	while( ffi != folderFiles.end() ) {
		CheckCancel();
		if( !ffi->second.IsStillThere && ffi->second.IsFolder ) {
			// we need to delete this folder
			CPaths path;
			path.PathID = ffi->second.PathFileID;
			path.DbDelete();
			nDeletedFolders++;
		}
		ffi++;
	}

}

int64_t CCatalogVolumeFunctions::WritePathRow( wxString path, int64_t VolumeID, CNullableLong& FatherID ) {
	wxFileName dirName( path, wxEmptyString );
	CPaths pth;
	pth.VolumeID = VolumeID;
	pth.PathName = dirName.GetPath(0);
	pth.PathName = pth.PathName.AfterLast( wxFileName::GetPathSeparator() );	// only takes the last part of the full path
	pth.FatherID = FatherID;
	pth.DbInsert();

	return pth.PathID;
}

void CCatalogVolumeFunctions::ReadFolderFilesFromDB( map<wxString, CFileData> &m, int64_t pathID ) {

	CFiles files;
	files.DBStartQueryListFilesForUpdate( pathID );
	while( !files.IsEOF() ) {
		CFileData *fd = new CFileData();
		fd->IsFolder = files.IsFolder();
		fd->FileID = files.FileID;
		fd->DateTime = files.DateTime;
		fd->FileSize = files.FileSize;
		fd->PathFileID = files.PathFileID;
		fd->HasAudioMetadata = files.HasAudioMetadata;

		m.insert( FDPair(files.FileName, *fd) );
		delete fd;

		files.DBNextRow();
	}
}

bool CCatalogVolumeFunctions::UpdateAudioMetadata( const wxString& fullPath, const wxString& fileExt,
	int64_t fileID, bool hasMetadata, bool fileChanged ) {

	if( !m_CatalogAudioMetadata || !CAudioMetadata::IsAudioExtension( fileExt ) )
		return false;
	// An unchanged file with a metadata row needs no disk access.
	if( hasMetadata && !fileChanged )
		return false;

	CFilesAudioMetadata metaData;
	metaData.FileID = fileID;
	if( CAudioMetadata::ReadAudioMetadata( fullPath, metaData ) ) {
		if( hasMetadata )
			metaData.DbDelete();
		metaData.DbInsert();
		return true;
	}
	// Tags may have been removed from a previously cataloged file.
	if( hasMetadata ) {
		metaData.DbDelete();
		return true;
	}
	return false;
}

// add a file to the database
void CCatalogVolumeFunctions::AddFileToDB( wxString &path, wxString &fileName, CNullableLong &PathID ) {
	wxFileName fn( path, fileName );
	CFiles file;
	file.FileName = fileName;
	file.FileExt = fn.GetExt();
	if( file.FileExt.Len() > 30 ) file.FileExt = wxEmptyString;	// such a long extension is surely a meaningless temporary file
	file.DateTime = fn.GetModificationTime();
	if( !CUtils::FileIsLink(fn.GetFullPath()) )
		file.FileSize = fn.GetSize();
	else
		file.FileSize = 0;	// store symlinks as files with zero lenght
	file.PathID = PathID;
	file.PathFileID.SetNull(true);
	file.DbInsert();
	nAddedFiles++;

	if( CAudioMetadata::IsAudioExtension(file.FileExt) && m_CatalogAudioMetadata ) {
		CFilesAudioMetadata metaData;
		if( CAudioMetadata::ReadAudioMetadata( fn.GetFullPath(), metaData ) ) {
			metaData.FileID = file.FileID;
			metaData.DbInsert();
		}
	}
}

void CCatalogVolumeFunctions::AddFolderToDB( wxString &path, wxString &fileName, CNullableLong &PathID, CBaseDB* db, int64_t VolumeID ) {
	wxFileName dirName( path, wxEmptyString );
	dirName.AppendDir( fileName );

	// stores the folder as a file to simplify data retrieval
	CFiles file;
	file.FileName = fileName;
	file.FileExt = wxEmptyString;
	file.DateTime = dirName.GetModificationTime();
	file.FileSize = 0;
	file.PathID = PathID;

	if( !CUtils::FileIsLink(dirName.GetFullPath()) ) {
		CNullableLong nl;
		nl.SetNull( true );
		CatalogUpdateSingleFolder( db, dirName.GetPath(), VolumeID, nl, PathID, &file );
	}
	else {
		// store a symlink to a path as a zero length file
		file.PathFileID.SetNull(true);
		file.DbInsert();
	}
}

void CCatalogVolumeFunctions::UpdateVolume( wxString volumePath, int64_t volumeID ) {

	if( !wxDirExists( volumePath ) )
		throw CDataErrorException( _("The volume path does not exists"), CDataErrorException::ecFileSystem );

	// updating a volume writes to the catalog: switch it to read-write if needed
	CBaseDB* db = CBaseDB::GetDatabase();
	db->EnsureWritable();

	// starts a transaction
	db->TransactionStart();
	CatalogTransactionGuard transaction( db );

	wxFileName dirName( volumePath, wxEmptyString );

	// retrieves the id of the root folder
	int64_t rootPathID = -1;
	CPaths pth;
	CNullableLong nl;
	nl.SetNull(true);
	pth.DBStartQueryListPaths( volumeID, nl );
	while( !pth.IsEOF() ) {
		// this query should return only one row
		rootPathID = pth.PathID;
		pth.DBNextRow();
	}

	nUpdatedFiles = nAddedFiles = nDeletedFiles = nDeletedFolders = nUnchangedFiles = 0;

	// catalogs the folders
	CNullableLong FatherID;
	FatherID.SetNull(true);
	CNullableLong nlPathID( rootPathID );
#ifdef __WXMSW__
	CatalogUpdateSingleFolderWindows( db, volumePath, volumeID, nlPathID, FatherID, NULL );
#else
	CatalogUpdateSingleFolder( db, volumePath, volumeID, nlPathID, FatherID, NULL );
#endif

	// update the database statistics, useful after a massive change
	db->UpdateStatistics( CBaseDB::usAll );

    // store the new physical path for this volume and the update date
    CVolumes vol( volumeID );
    vol.PhysicalPath = volumePath;
    vol.LastUpdateDate = wxDateTime::Now();
    SetVolumeSpaceSnapshot( vol, volumePath );
    vol.DbUpdate();

	bool doCommit = true;
	if( statText != NULL ) {
		// we are called from a GUI window so we show a report
		wxString msg = _("Number of added files: ") + CUtils::long2string(nAddedFiles) + wxT("\n");
		msg += _("Number of updated files: ") + CUtils::long2string(nUpdatedFiles) + wxT("\n");
		msg += _("Number of deleted files (not counting those in deleted folders): ") + CUtils::long2string(nDeletedFiles) + wxT("\n");
		msg += _("Number of deleted folders: ") + CUtils::long2string(nDeletedFolders) + wxT("\n");
		msg += _("Number of unchanged files: ") + CUtils::long2string(nUnchangedFiles) + wxT("\n") + wxT("\n");
		msg += _("Do you really want to update the volume?");
		doCommit = CUtils::MsgAskYes( msg );
	}

	// commits the transaction
	if( doCommit )
		transaction.Commit();
	else
		db->TransactionRollback();

}

