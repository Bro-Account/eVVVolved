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

#include "firebird_db.h"
#include "data_error.h"

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

using namespace IBPP;

// The embedded engine needs exclusive access to the catalog file. When another
// program holds it open the engine's own failure is unreliable (the attach can
// even appear to succeed and leave the engine in a state where the follow-up
// header probe crashes), so check the file before handing it over.
static bool CatalogFileIsLocked( const wxString& fileName )
{
	if( fileName.empty() || !wxFileName::FileExists( fileName ) )
		return false;

	wxLogNull noLog;	// a failure here is expected, not an error to report
	wxFile file;
	return !file.Open( fileName, wxFile::read );
}

// Firebird 5 refuses to open a catalog created by VVV 1.5 or older (Firebird
// 2.x, ODS 11). Its attach error does not always reach IBPP as a SQLException
// (the attach can appear to succeed and the follow-up ODS probe then fails
// with a LogicException), so inspect the database header page first. This keeps
// the existing ecWrongODS handling and its "convert the catalog" message.
static bool IsUnsupportedOldCatalog( const wxString& fileName )
{
	if( fileName.empty() || !wxFileName::FileExists( fileName ) )
		return false;

	wxLogNull noLog;
	wxFile file;
	if( !file.Open( fileName, wxFile::read ) )
		return false;

	unsigned char header[20] = { 0 };
	const ssize_t bytesRead = file.Read( header, sizeof(header) );
	file.Close();
	if( bytesRead != (ssize_t) sizeof(header) || header[0] != 1 )
		return false;	// not a Firebird database header page

	const unsigned int odsVersion = header[18] | ( (unsigned int) header[19] << 8 );
	if( (odsVersion & 0x8000) == 0 )
		return false;	// unknown format: let Firebird report the error

	// ODS 11 is Firebird 2.x (VVV 1.5 and older); Firebird 3 uses ODS 12.
	return ( odsVersion & 0xFF ) <= 11;
}

// A catalog flagged read-only in its header page (hdr_read_only, flags at
// offset 42, bit 0x20) is never written by the engine: no garbage collection,
// no transaction inventory updates. This is what keeps a synced catalog file
// untouched when it is only opened to read it. The flag must be read before
// attaching: attaching an unflagged catalog already writes a few bytes.
static bool IsCatalogReadOnly( const wxString& fileName )
{
	if( fileName.empty() || !wxFileName::FileExists( fileName ) )
		return false;

	wxLogNull noLog;
	wxFile file;
	if( !file.Open( fileName, wxFile::read ) )
		return false;

	unsigned char header[44] = { 0 };
	const ssize_t bytesRead = file.Read( header, sizeof(header) );
	file.Close();
	if( bytesRead != (ssize_t) sizeof(header) || header[0] != 1 )
		return false;

	const unsigned int flags = header[42] | ( (unsigned int) header[43] << 8 );
	return ( flags & 0x20 ) != 0;
}

CFirebirdDB::CFirebirdDB( wxString serverName, wxString databaseName, wxString userName, wxString password )
{
	this->serverName = serverName;
	this->databaseName = databaseName;
	this->userName = userName;
	this->password = password;
	isReadOnly = false;

	db = DatabaseFactory( CUtils::wx2std(serverName), CUtils::wx2std(databaseName), CUtils::wx2std(userName), CUtils::wx2std(password) );
	tr = NULL;
}

CFirebirdDB::~CFirebirdDB(void)
{
}

void CFirebirdDB::Connect(void) {
	isReadOnly = false;

	// A catalog created by VVV 1.5 or older cannot be opened by Firebird 5.
	// Check the ODS version first so the user gets the "convert the catalog"
	// message instead of an IBPP LogicException.
	if( serverName.empty() ) {
		if( CatalogFileIsLocked( databaseName ) )
			throw CDataErrorException( wxT("The catalog could not be opened: it may be in use by another program."), CDataErrorException::ecCatalogInUse );

		if( IsUnsupportedOldCatalog( databaseName ) )
			throw CDataErrorException( wxT("This catalog uses an unsupported on-disk structure."), CDataErrorException::ecWrongODS );

		// A flagged catalog is attached read-only by the engine, so this plain
		// attach does not modify the file at all.
		isReadOnly = IsCatalogReadOnly( databaseName );
	}

	try {
		db->Connect();
	}
	catch( IBPP::SQLException& e ) {
		CDataErrorException::ErrorCause ec;
		if( CDataErrorException::ConvertFirebirdError( e.EngineCode(), ec )  )
			throw CDataErrorException( e.ErrorMessage(), ec );
		else
			throw;
	}
	catch( IBPP::LogicException& ) {
		// IBPP reports a LogicException when the attach itself did not fail but
		// the database header could not be read. In practice this is a file
		// that another program holds open: embedded Firebird needs exclusive
		// access to the catalog file.
		throw CDataErrorException( wxT("The catalog could not be opened: it may be in use by another program."), CDataErrorException::ecCatalogInUse );
	}

	if( !serverName.empty() ) {
		// A server catalog can be stored with Firebird's read-only header flag,
		// which cannot be seen in the client-side file. Ask the server instead:
		// MON$READ_ONLY exists in Firebird 5. On an older server the query
		// fails and the catalog is treated as writable (the engine still
		// reports its own error on the first write).
		try {
			Transaction infoTr = TransactionFactory( db, amRead );
			infoTr->Start();
			Statement infoSt = StatementFactory( db, infoTr );
			infoSt->Execute( "SELECT MON$READ_ONLY FROM MON$DATABASE" );
			int32_t readOnly = 0;
			if( infoSt->Fetch() )
				infoSt->Get( 1, readOnly );
			infoSt->Close();
			infoTr->Commit();
			isReadOnly = ( readOnly != 0 );
		}
		catch( ... ) {
			isReadOnly = false;
		}
	}
}

bool CFirebirdDB::TestServerConnection( wxString serverName, wxString userName, wxString password ) {
	// Attaching to a database that does not exist still tells us whether the
	// server answered and whether it accepted the login.
	IBPP::Database db = IBPP::DatabaseFactory( CUtils::wx2std(serverName), "vvv-connection-probe", CUtils::wx2std(userName), CUtils::wx2std(password) );

	try {
		db->Connect();
		db->Disconnect();
	}
	catch( IBPP::SQLException& e ) {
		// 335544721: host unreachable; 335544472: invalid user or password.
		// Other errors (such as "database not found") mean the login worked.
		if( e.EngineCode() == 335544721 || e.EngineCode() == 335544472 )
			return false;
	}
	catch( IBPP::LogicException& ) {
		return false;
	}
	return true;
}

void CFirebirdDB::Disconnect(void) {
	db->Disconnect();
}

void CFirebirdDB::SetReadOnly( bool readOnly ) {
	// Only embedded (local file) catalogs: the persistent header flag is what
	// keeps a synced catalog file untouched. Server catalogs keep their old
	// behaviour.
	if( !serverName.empty() )
		return;
	if( isReadOnly == readOnly )
		return;
	if( !db->Connected() )
		return;	// nothing to switch: the next attach picks up the header flag

	const bool wasReadOnly = isReadOnly;
	if( db->Connected() )
		db->Disconnect();
	tr = NULL;	// Disconnect() rolled back any transaction on the old attachment

	// The flag change is part of the DPB of the attach: the new attachment
	// already uses the requested mode, so no second attach is needed.
	db = DatabaseFactory( CUtils::wx2std(serverName), CUtils::wx2std(databaseName), CUtils::wx2std(userName), CUtils::wx2std(password) );
	db->SetAttachReadOnlyMode( readOnly );
	try {
		db->Connect();
		isReadOnly = readOnly;
	}
	catch( IBPP::Exception& ) {
		// Changing the flag needs exclusive access. Reopen in the previous mode
		// so the caller can keep using the catalog, then report the failure.
		db = DatabaseFactory( CUtils::wx2std(serverName), CUtils::wx2std(databaseName), CUtils::wx2std(userName), CUtils::wx2std(password) );
		try {
			db->Connect();
			isReadOnly = wasReadOnly;
		}
		catch( ... ) {
		}
		throw CDataErrorException( wxT("The catalog is in use by another program, so its read-only mode could not be changed. Close the other program and try again."), CDataErrorException::ecCatalogInUse );
	}
}

void CFirebirdDB::EnsureWritable(void) {
	if( !isReadOnly )
		return;
	if( tr != NULL ) {
		// A write inside an already started transaction cannot switch the
		// attachment mode: the caller must call EnsureWritable() before it
		// starts the transaction.
		throw CDataErrorException( wxT("The catalog is read-only and cannot be switched to editing mode now."), CDataErrorException::ecCatalogInUse );
	}
	if( !serverName.empty() ) {
		// The flag belongs to the shared database, not to this file: do not
		// change it behind the backs of the other users of the server.
		throw CDataErrorException( wxT("The catalog is read-only on the database server. A server administrator must set it to read-write (for example with gfix -mode read_write) before it can be edited."), CDataErrorException::ecCatalogInUse );
	}
	SetReadOnly( false );
}

void CFirebirdDB::TransactionStart( bool readOnly ) {
	tr = TransactionFactory( db, readOnly ? amRead : amWrite );
	tr->Start();
}

void CFirebirdDB::TransactionCommit(void) {
	if( tr == NULL )
		return;
	tr->Commit();
	tr = NULL;
}

void CFirebirdDB::TransactionCommitRetain(void) {
	if( tr == NULL )
		return;
	tr->CommitRetain();
}

void CFirebirdDB::TransactionRollback(void) {
	if( tr == NULL )
		return;
	tr->Rollback();
	tr = NULL;
}

bool CFirebirdDB::TransactionIsOpened(void) {
	return (tr != NULL);
}

static void WaitForService( Service& svc, const CBaseDB::ProgressCallback& progress )
{
	// Verbose service mode makes WaitMsg() return one line at a time. Calling
	// Wait() instead would block the UI thread for the whole backup/restore.
	while( svc->WaitMsg() != NULL ) {
		if( progress )
			progress();
	}
}

void CFirebirdDB::CreateDatabaseOnDisk( wxString serverName, wxString userName, wxString password, wxString backupName, wxString databaseName, ProgressCallback progress ) {

	Service svc = ServiceFactory( CUtils::wx2std(serverName), CUtils::wx2std(userName), CUtils::wx2std(password) );
	svc->Connect();
	svc->StartRestore( CUtils::wx2std(backupName), CUtils::wx2std(databaseName), 8192, IBPP::brVerbose );
	WaitForService( svc, progress );
	svc->Disconnect();
}

void CFirebirdDB::BackupDatabase( wxString serverName, wxString userName, wxString password, wxString backupName, wxString databaseName, ProgressCallback progress ) {
	Service svc = ServiceFactory( CUtils::wx2std(serverName), CUtils::wx2std(userName), CUtils::wx2std(password) );
	svc->Connect();
	svc->StartBackup( CUtils::wx2std(databaseName), CUtils::wx2std(backupName), IBPP::brVerbose );
	WaitForService( svc, progress );
	svc->Disconnect();
}


int CFirebirdDB::GetDatabaseVersion(void) {
	int64_t tmp = 0;
	int currentVersion = 0;

	TransactionStart();
	Statement st = StatementFactory( GetIBPPDB(), TransactionGetReference() );
	try {
		st->Prepare( "SELECT DB_VERSION FROM SERVICE WHERE SERVICE_ID = 1" );
		st->Execute();
		if( st->Fetch() && !st->IsNull( "DB_VERSION" ) )
			st->Get( "DB_VERSION", tmp );
		currentVersion = tmp;
	}
	catch( IBPP::SQLException& e ) {
		if( e.EngineCode() == 335544569 ) {
			// table not found: this is a very old database that does not contain the SERVICE table
			// we must create that table
			st->ExecuteImmediate( "CREATE TABLE SERVICE (SERVICE_ID BIGINT NOT NULL, DB_VERSION INTEGER NOT NULL)" );
			st->ExecuteImmediate( "ALTER TABLE SERVICE ADD CONSTRAINT PK_SERVICE PRIMARY KEY (SERVICE_ID)" );
			st->ExecuteImmediate( "UPDATE RDB$RELATIONS SET RDB$DESCRIPTION = 'This table contains service data' WHERE (RDB$RELATION_NAME = 'SERVICE')" );
			tr->CommitRetain();
			st->ExecuteImmediate( "INSERT INTO SERVICE (SERVICE_ID, DB_VERSION) VALUES (1, 0)" );
			currentVersion = 0;
		}
		else {
			TransactionRollback();
			throw;
		}
	}
	TransactionCommit();

	return currentVersion;
}


void CFirebirdDB::UpgradeDatabase( int currentVersion, int finalDBVersion ) {

	// an upgrade writes to the catalog, so a read-only one must be switched
	EnsureWritable();

	// open the database containing the metadata changes and reads them
	Database upgDb = DatabaseFactory( CUtils::wx2std(serverName), CUtils::wx2std(CUtils::GetStructUpdateDbName()), CUtils::wx2std(userName), CUtils::wx2std(password) );
	upgDb->Connect();
	Transaction upgTr = TransactionFactory( upgDb );
	upgTr->Start();
	wxString sql = wxT("SELECT VERSION_NUMBER, SCRIPT_CODE FROM UPDATE_SCRIPTS WHERE VERSION_NUMBER > ") + CUtils::long2string(currentVersion) + wxT(" AND VERSION_NUMBER <= ") + CUtils::long2string(finalDBVersion) + wxT(" ORDER BY VERSION_NUMBER");
	Statement stUpg = StatementFactory( upgDb, upgTr );
	stUpg->Execute( CUtils::DBwx2std(sql) );
	wxArrayString scripts;
	wxArrayString versions;
	int finalVersion = 0;
	while( stUpg->Fetch() ) {
		string s;
		stUpg->Get( "VERSION_NUMBER", finalVersion );
		stUpg->Get( "SCRIPT_CODE", s );
		scripts.Add( CUtils::DBstd2wx(s) );
		versions.Add( CUtils::long2string(finalVersion) );
	}
	upgTr->Commit();
	upgDb->Disconnect();

	if( scripts.IsEmpty() ) {
		// The structure-update database is older than this executable expects
		// (or has no matching script): the loop below would otherwise stamp the
		// catalog with DB_VERSION 0 and the next open would treat it as
		// pre-unicode.
		throw CDataErrorException( _("This catalog has been created with a previous version of the program and it needs to be upgraded, but the file containing the upgrades list is missing.\n\nYou can try reinstalling the program to solve this problem."), CDataErrorException::ecFileSystem );
	}
	wxASSERT( finalVersion > currentVersion );

	// now "scripts" contains all the scripts that must be executed to upgrade the current database

	// execute all the scripts
	TransactionStart();
	Statement st = StatementFactory( GetIBPPDB(), TransactionGetReference() );
	for( int k = 0; k < (int) scripts.GetCount(); k ++ ) {
		st->ExecuteImmediate( CUtils::DBwx2std(scripts[k]) );
		sql = wxT("UPDATE SERVICE SET DB_VERSION = ") + versions[k] + wxT(" WHERE SERVICE_ID = 1");
		st->ExecuteImmediate( CUtils::DBwx2std(sql) );
		TransactionCommitRetain();
	}
	sql = wxT("UPDATE SERVICE SET DB_VERSION = ") + CUtils::long2string(finalVersion) + wxT(" WHERE SERVICE_ID = 1");
	st->ExecuteImmediate( CUtils::DBwx2std(sql) );
	TransactionCommit();

}

void CFirebirdDB::UpdateStatistics( UpdateStatisticsTables ust ) {

	// statistics are stored in the catalog: this is a write
	EnsureWritable();

	bool inTransaction = TransactionIsOpened();
	if( !inTransaction ) {
		TransactionStart();
	}
	try {
		Statement st = StatementFactory( GetIBPPDB(), TransactionGetReference() );
		st->Prepare( "EXECUTE PROCEDURE SP_SET_STATISTICS_TABLE( ? )" );

		if( ust == usAll || ust == usPhysical ) {
			st->Set( 1, "VOLUMES" );
			st->Execute();
			st->Set( 1, "PATHS" );
			st->Execute();
			st->Set( 1, "FILES" );
			st->Execute();
			st->Set( 1, "FILES_AUDIO_METADATA" );
			st->Execute();
		}
		if( ust == usAll || ust == usVirtual ) {
			st->Set( 1, "VIRTUAL_PATHS" );
			st->Execute();
			st->Set( 1, "VIRTUAL_FILES" );
			st->Execute();
		}

		if( !inTransaction ) {
			TransactionCommit();
		}
	}
	catch( ... ) {
		if( !inTransaction )
			TransactionRollback();
		// Statistics only speed up queries: a failure here (for example a
		// server user without ALTER rights on the catalog tables, or a
		// read-only catalog) must not abort the operation that changed the
		// data. The caller's transaction is left usable and can still commit.
		wxLogDebug( wxT("Updating catalog statistics failed; continuing without them") );
	}
}


