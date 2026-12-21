/*
	This file is part of VVV (Virtual Volumes View)

	Copyright (C) 2026, the eVVVolved project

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

// Database-layer tests (no GUI): run with
//   ctest --test-dir <build dir> -C Release
// The argument is the empty schema-25 backup (VVV.fbk). It is restored into a
// temp catalog, made writable and filled with a small synthetic tree; the
// original is never modified.

#include "data_interface/base_db.h"
#include "data_interface/files.h"
#include "data_interface/paths.h"
#include "data_interface/volumes.h"

#include <wx/datetime.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/string.h>

#include <iostream>
#include <map>

static int g_Failures = 0;

static void Check( bool condition, const wxString& what )
{
	if( !condition ) {
		std::cerr << "FAIL: " << what.utf8_str() << "\n";
		g_Failures++;
	}
}

static void CheckEqual( const wxString& actual, const wxString& expected, const wxString& what )
{
	if( actual != expected ) {
		std::cerr << "FAIL: " << what.utf8_str() << ": got \"" << actual.utf8_str()
		          << "\", expected \"" << expected.utf8_str() << "\"\n";
		g_Failures++;
	}
}

static void CheckLong( int64_t actual, int64_t expected, const wxString& what )
{
	if( actual != expected ) {
		std::cerr << "FAIL: " << what.utf8_str() << ": got " << actual
		          << ", expected " << expected << "\n";
		g_Failures++;
	}
}

int main( int argc, char** argv )
{
	if( argc < 2 ) {
		std::cerr << "usage: vvv_data_tests <catalog>\n";
		return 2;
	}

	const wxString backup = wxString::FromUTF8( argv[1] );
	if( !wxFileName::FileExists( backup ) ) {
		std::cerr << "backup not found: " << backup.utf8_str() << "\n";
		return 2;
	}

	// build a disposable catalog from the empty schema-25 template, the same
	// way "New catalog" does; the temp name must not exist yet for the restore
	const wxString catalog = wxFileName::CreateTempFileName( wxT("vvv-data-test") );
	if( catalog.empty() ) {
		std::cerr << "cannot create a temp catalog name\n";
		return 2;
	}
	wxRemoveFile( catalog );

	int exitCode = 1;
	CBaseDB::CreateFirebirdDatabaseOnDisk( wxEmptyString, wxT("SYSDBA"), wxT("masterkey"), backup, catalog );
	CBaseDB::CreateFirebirdDatabase( wxEmptyString, catalog, wxT("SYSDBA"), wxT("masterkey") );
	CBaseDB* db = CBaseDB::GetDatabase();
	bool connected = false;
	try {
		db->Connect();
		connected = true;
		Check( db->IsReadOnly(), wxT("fixture opens read-only") );
		db->EnsureWritable();
		Check( !db->IsReadOnly(), wxT("writable after EnsureWritable") );
		CheckLong( db->GetDatabaseVersion(), 25, wxT("schema version") );

		long volumeID = 0, rootA = 0, childAB = 0, childABC = 0, rootD = 0;

		db->TransactionStart();
		{
			CVolumes v;
			v.VolumeName = wxT("Test volume");
			v.PhysicalPath = wxT("C:\\Test");
			v.CatalogDate = wxDateTime( 1, wxDateTime::Jan, 2026 );
			v.LastUpdateDate = v.CatalogDate;
			v.TotalSpace = 1000000;
			v.FreeSpace = 400000;
			v.DbInsert();
			volumeID = v.VolumeID;
		}
		{
			CPaths p;
			p.PathName = wxT("root");
			p.VolumeID = volumeID;
			p.FatherID.SetNull( true );
			p.DbInsert();
			rootA = p.PathID;
		}
		{
			CPaths p;
			p.PathName = wxT("beta");
			p.VolumeID = volumeID;
			p.FatherID = rootA;
			p.DbInsert();
			childAB = p.PathID;
		}
		{
			CPaths p;
			p.PathName = wxT("gamma");
			p.VolumeID = volumeID;
			p.FatherID = childAB;
			p.DbInsert();
			childABC = p.PathID;
		}
		{
			CPaths p;
			p.PathName = wxT("delta");
			p.VolumeID = volumeID;
			p.FatherID.SetNull( true );
			p.DbInsert();
			rootD = p.PathID;
		}
		{
			CFiles f;
			f.FileName = wxT("one");
			f.FileExt = wxT("txt");
			f.FileSize = 100;
			f.DateTime = wxDateTime( 2, wxDateTime::Jan, 2026 );
			f.PathID = rootA;
			f.PathFileID.SetNull( true );
			f.DbInsert();
		}
		{
			CFiles f;
			f.FileName = wxT("two");
			f.FileExt = wxT("txt");
			f.FileSize = 200;
			f.DateTime = wxDateTime( 2, wxDateTime::Jan, 2026 );
			f.PathID = childAB;
			f.PathFileID.SetNull( true );
			f.DbInsert();
		}
		{
			CFiles f;
			f.FileName = wxT("three");
			f.FileExt = wxT("txt");
			f.FileSize = 300;
			f.DateTime = wxDateTime( 2, wxDateTime::Jan, 2026 );
			f.PathID = childABC;
			f.PathFileID.SetNull( true );
			f.DbInsert();
		}
		{
			CFiles f;
			f.FileName = wxT("four");
			f.FileExt = wxT("txt");
			f.FileSize = 400;
			f.DateTime = wxDateTime( 2, wxDateTime::Jan, 2026 );
			f.PathID = rootD;
			f.PathFileID.SetNull( true );
			f.DbInsert();
		}

		// IDs beyond 2^31: they must survive the insert, the read-back and the
		// stored procedures, not just the IBPP bind
		const int64_t bigPathID = 3000000000LL;
		const int64_t bigFileID = 3000000001LL;
		{
			CPaths p;
			p.PathID = bigPathID;
			p.PathName = wxT("big");
			p.VolumeID = volumeID;
			p.FatherID = rootD;   // separate subtree: keeps the size checks above simple
			p.DbInsert();
		}
		{
			CFiles f;
			f.FileID = bigFileID;
			f.FileName = wxT("bigfile");
			f.FileExt = wxT("bin");
			f.FileSize = 50;
			f.DateTime = wxDateTime( 2, wxDateTime::Jan, 2026 );
			f.PathID = bigPathID;
			f.PathFileID.SetNull( true );
			f.DbInsert();
		}
		db->TransactionCommit();

		// read the records back through the same classes the app uses
		CVolumes vRead( volumeID );
		CheckEqual( vRead.VolumeName, wxT("Test volume"), wxT("volume name round-trip") );
		Check( vRead.TotalSpace.GetValue() == 1000000, wxT("total space round-trip") );
		Check( vRead.FreeSpace.GetValue() == 400000, wxT("free space round-trip") );
		Check( vRead.HasSpaceInfo(), wxT("space info present") );

		CPaths pRead( childABC );
		CheckEqual( pRead.PathName, wxT("gamma"), wxT("path name round-trip") );

		// the stored procedure builds volume name + path names below the root:
		// the first path level is represented by the volume name itself
		const wxString sep( wxFileName::GetPathSeparator() );
		CheckEqual( CPaths::GetFullPath( rootA ), wxT("Test volume"), wxT("full path of the root") );
		CheckEqual( CPaths::GetFullPath( childAB ),
		            wxT("Test volume") + sep + wxT("beta"),
		            wxT("full path of a child") );
		CheckEqual( CPaths::GetFullPath( childABC ),
		            wxT("Test volume") + sep + wxT("beta") + sep + wxT("gamma"),
		            wxT("full path of a grandchild") );

		// root contains 100 + 200 + 300 bytes in its subtree
		long nFiles = 0, nFolders = 0;
		wxLongLong size = CPaths::GetFullSize( rootA, &nFiles, &nFolders );
		Check( size.GetValue() == 600, wxT("recursive size of the root") );

		// direct subfolder beta: 200 + 300 bytes
		std::map<int64_t, wxLongLong> sizes;
		CPaths::GetChildrenFullSizes( rootA, sizes );
		CheckLong( (int64_t) sizes.size(), 1, wxT("one direct child of the root") );
		if( sizes.size() == 1 ) {
			CheckLong( sizes.begin()->first, childAB, wxT("direct child id") );
			Check( sizes.begin()->second.GetValue() == 500, wxT("direct child size") );
		}
		Check( rootD != 0, wxT("second root path inserted") );

		// a path beyond 2^31 is stored and queried as a 64-bit ID
		CPaths bigRead( bigPathID );
		CheckEqual( bigRead.PathName, wxT("big"), wxT("big path id round-trip") );
		CheckEqual( CPaths::GetFullPath( bigPathID ),
		            wxT("Test volume") + sep + wxT("big"),
		            wxT("full path of the big id") );
		CheckLong( CFiles::GetPathID( bigFileID ), bigPathID, wxT("big file id round-trip") );

		exitCode = ( g_Failures == 0 ) ? 0 : 1;
	}
	catch( const std::exception& e ) {
		std::cerr << "EXCEPTION: " << e.what() << "\n";
	}
	catch( ... ) {
		std::cerr << "EXCEPTION (unknown)\n";
	}

	if( connected ) {
		try { db->Disconnect(); } catch( ... ) {}
	}
	CBaseDB::DeleteFirebirdDatabase();
	wxRemoveFile( catalog );

	if( exitCode == 0 )
		std::cout << "All data layer tests passed.\n";
	return exitCode;
}
