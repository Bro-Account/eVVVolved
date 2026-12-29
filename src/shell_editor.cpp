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

#include <algorithm>
#include <cerrno>
#include <string>

#ifdef _WIN32
#include "wx/defs.h"
#include "wx/msw/wrapwin.h"
#else
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "shell_editor.h"

namespace {

// width of a character in terminal cells: enough of the East Asian wide and
// combining ranges for names, without depending on the C library wcwidth
int CharWidth( wxUniChar ch ) {
	const unsigned long c = ch.GetValue();
	if( c == 0 || c < 0x20 || ( c >= 0x7f && c < 0xa0 ) )
		return 0;
	if( ( c >= 0x0300 && c <= 0x036f ) || ( c >= 0x1ab0 && c <= 0x1aff )
		|| ( c >= 0x1dc0 && c <= 0x1dff ) || ( c >= 0x20d0 && c <= 0x20ff )
		|| ( c >= 0xfe20 && c <= 0xfe2f ) )
		return 0;
	if( c == 0x200b || c == 0x200c || c == 0x200d || ( c >= 0xfe00 && c <= 0xfe0f ) )
		return 0;
	if( ( c >= 0x1100 && c <= 0x115f ) || ( c >= 0x2e80 && c <= 0xa4cf && c != 0x303f )
		|| ( c >= 0xac00 && c <= 0xd7a3 ) || ( c >= 0xf900 && c <= 0xfaff )
		|| ( c >= 0xfe30 && c <= 0xfe6f ) || ( c >= 0xff00 && c <= 0xff60 )
		|| ( c >= 0xffe0 && c <= 0xffe6 ) || ( c >= 0x1f300 && c <= 0x1faff )
		|| ( c >= 0x20000 && c <= 0x3fffd ) )
		return 2;
	return 1;
}

wxString CommonPrefix( const wxArrayString& values ) {
	if( values.IsEmpty() )
		return wxEmptyString;
	wxString prefix = values[0];
	for( size_t i = 1; i < values.GetCount() && !prefix.empty(); i++ ) {
		const wxString& value = values[i];
		size_t n = std::min( prefix.length(), value.length() );
		size_t k = 0;
		while( k < n && prefix[k] == value[k] )
			k++;
		prefix = prefix.Left( k );
	}
	return prefix;
}

} // namespace

CShellLineEditor::CShellLineEditor( CompletionFunc completion )
	: m_completion( completion ), m_historyPos( 0 ), m_cursor( 0 ), m_lastWidth( 0 )
#ifdef _WIN32
	, m_inputHandle( NULL ), m_outputHandle( NULL )
#endif
{
}

int CShellLineEditor::DisplayWidth( const wxString& text ) const {
	int width = 0;
	for( size_t i = 0; i < text.length(); i++ )
		width += CharWidth( text[i] );
	return width;
}

int CShellLineEditor::TerminalWidth() const {
#ifdef _WIN32
	CONSOLE_SCREEN_BUFFER_INFO info;
	if( m_outputHandle != NULL && GetConsoleScreenBufferInfo( (HANDLE) m_outputHandle, &info ) )
		return info.srWindow.Right - info.srWindow.Left + 1;
#else
	struct winsize ws;
	if( ioctl( STDOUT_FILENO, TIOCGWINSZ, &ws ) == 0 && ws.ws_col > 0 )
		return ws.ws_col;
#endif
	return 80;
}

void CShellLineEditor::WriteOut( const wxString& text ) {
	if( text.empty() )
		return;
#ifdef _WIN32
	if( m_outputHandle == NULL )
		return;
	const wchar_t* ptr = text.wc_str();
	size_t remaining = text.length();
	while( remaining > 0 ) {
		DWORD written = 0;
		DWORD chunk = (DWORD) std::min<size_t>( remaining, 4096 );
		if( !WriteConsoleW( (HANDLE) m_outputHandle, ptr, chunk, &written, NULL ) || written == 0 )
			break;
		ptr += written;
		remaining -= written;
	}
#else
	const wxCharBuffer buffer = text.utf8_str();
	const char* ptr = buffer.data();
	size_t remaining = buffer.length();
	while( remaining > 0 ) {
		ssize_t written = write( STDOUT_FILENO, ptr, remaining );
		if( written < 0 ) {
			if( errno == EINTR )
				continue;
			break;
		}
		ptr += written;
		remaining -= (size_t) written;
	}
#endif
}

void CShellLineEditor::Insert( const wxString& text ) {
	if( text.empty() )
		return;
	m_buffer.insert( m_cursor, text );
	m_cursor += text.length();
}

void CShellLineEditor::Backspace() {
	if( m_cursor == 0 )
		return;
	m_buffer.erase( m_cursor - 1, 1 );
	m_cursor--;
}

void CShellLineEditor::Delete() {
	if( m_cursor >= m_buffer.length() )
		return;
	m_buffer.erase( m_cursor, 1 );
}

void CShellLineEditor::MoveLeft() {
	if( m_cursor > 0 )
		m_cursor--;
}

void CShellLineEditor::MoveRight() {
	if( m_cursor < m_buffer.length() )
		m_cursor++;
}

void CShellLineEditor::MoveHome() {
	m_cursor = 0;
}

void CShellLineEditor::MoveEnd() {
	m_cursor = m_buffer.length();
}

void CShellLineEditor::KillToStart() {
	if( m_cursor == 0 )
		return;
	m_buffer.erase( 0, m_cursor );
	m_cursor = 0;
}

void CShellLineEditor::KillToEnd() {
	if( m_cursor < m_buffer.length() )
		m_buffer.erase( m_cursor );
}

void CShellLineEditor::HistoryPrevious() {
	if( m_history.IsEmpty() || m_historyPos == 0 )
		return;
	if( m_historyPos == m_history.GetCount() )
		m_historyDraft = m_buffer;
	m_historyPos--;
	m_buffer = m_history[m_historyPos];
	m_cursor = m_buffer.length();
}

void CShellLineEditor::HistoryNext() {
	if( m_historyPos >= m_history.GetCount() )
		return;
	m_historyPos++;
	if( m_historyPos == m_history.GetCount() )
		m_buffer = m_historyDraft;
	else
		m_buffer = m_history[m_historyPos];
	m_cursor = m_buffer.length();
}

void CShellLineEditor::Remember( const wxString& line ) {
	wxString trimmed = line;
	trimmed.Trim();
	trimmed.Trim( false );
	if( !trimmed.empty() && ( m_history.IsEmpty() || m_history.Last() != trimmed ) ) {
		m_history.Add( trimmed );
		if( m_history.GetCount() > 200 )
			m_history.RemoveAt( 0 );
	}
	m_historyPos = m_history.GetCount();
	m_historyDraft.clear();
}

void CShellLineEditor::Redraw() {
	const wxString text = m_prompt + m_buffer;
	const int width = DisplayWidth( text );
	WriteOut( wxT("\r") );
	WriteOut( text );
	if( m_lastWidth > width )
		WriteOut( wxString( wxT(' '), m_lastWidth - width ) );
	const int cursorColumn = DisplayWidth( m_prompt ) + DisplayWidth( m_buffer.Left( m_cursor ) );
	const int back = width - cursorColumn;
	if( back > 0 )
		WriteOut( wxString( wxT('\b'), back ) );
	m_lastWidth = width;
}

void CShellLineEditor::ShowCompletions( const wxArrayString& candidates ) {
	WriteOut( wxT("\r\n") );
	int maxWidth = 0;
	for( size_t i = 0; i < candidates.GetCount(); i++ )
		maxWidth = std::max( maxWidth, DisplayWidth( candidates[i] ) );
	const int columnWidth = maxWidth + 2;
	int columns = std::max( 1, TerminalWidth() / columnWidth );
	if( (size_t) columns > candidates.GetCount() )
		columns = (int) candidates.GetCount();
	const size_t rows = ( candidates.GetCount() + columns - 1 ) / columns;
	for( size_t row = 0; row < rows; row++ ) {
		wxString line;
		for( int column = 0; column < columns; column++ ) {
			const size_t index = (size_t) column * rows + row;
			if( index >= candidates.GetCount() )
				continue;
			line += candidates[index];
			bool hasNext = false;
			for( int nextColumn = column + 1; nextColumn < columns; nextColumn++ ) {
				if( (size_t) nextColumn * rows + row < candidates.GetCount() ) {
					hasNext = true;
					break;
				}
			}
			if( hasNext ) {
				const int padding = columnWidth - DisplayWidth( candidates[index] );
				if( padding > 0 )
					line += wxString( wxT(' '), padding );
			}
		}
		WriteOut( line );
		WriteOut( wxT("\r\n") );
	}
	m_lastWidth = 0;
	Redraw();
}

void CShellLineEditor::Complete() {
	if( !m_completion )
		return;
	wxArrayString candidates;
	try {
		candidates = m_completion( m_buffer );
	}
	catch( ... ) {
		return;
	}
	if( candidates.IsEmpty() )
		return;

	candidates.Sort();
	wxArrayString unique;
	for( size_t i = 0; i < candidates.GetCount(); i++ ) {
		if( unique.IsEmpty() || unique.Last() != candidates[i] )
			unique.Add( candidates[i] );
	}
	wxArrayString usable;
	for( size_t i = 0; i < unique.GetCount(); i++ ) {
		if( unique[i] != m_buffer )
			usable.Add( unique[i] );
	}
	if( usable.IsEmpty() )
		return;

	if( usable.GetCount() == 1 ) {
		m_buffer = usable[0];
		m_cursor = m_buffer.length();
		Redraw();
		return;
	}

	// the common prefix can include an opening quote that the typed token did
	// not have yet (all matches need quoting), so it does not have to start
	// with the old buffer; it only has to be longer to make progress
	const wxString prefix = CommonPrefix( usable );
	if( prefix.length() > m_buffer.length() ) {
		m_buffer = prefix;
		m_cursor = m_buffer.length();
		Redraw();
		return;
	}
	ShowCompletions( usable );
}

#ifdef _WIN32

bool CShellLineEditor::ReadKey( Key& key ) {
	HANDLE input = (HANDLE) m_inputHandle;
	for( ;; ) {
		INPUT_RECORD record;
		DWORD count = 0;
		if( !ReadConsoleInputW( input, &record, 1, &count ) )
			return false;
		if( count == 0 || record.EventType != KEY_EVENT )
			continue;
		const KEY_EVENT_RECORD& event = record.Event.KeyEvent;
		if( !event.bKeyDown )
			continue;

		const wchar_t ch = event.uChar.UnicodeChar;
		bool repeatableText = false;
		switch( event.wVirtualKeyCode ) {
			case VK_LEFT: key = Key( Key::left ); return true;
			case VK_RIGHT: key = Key( Key::right ); return true;
			case VK_UP: key = Key( Key::up ); return true;
			case VK_DOWN: key = Key( Key::down ); return true;
			case VK_HOME: key = Key( Key::home ); return true;
			case VK_END: key = Key( Key::end ); return true;
			case VK_DELETE: key = Key( Key::remove ); return true;
			case VK_BACK: key = Key( Key::backspace ); return true;
			case VK_TAB: key = Key( Key::tab ); return true;
			case VK_RETURN: key = Key( Key::enter ); return true;
			default: break;
		}
		if( ch == 0 )
			continue;
		switch( ch ) {
			case 0x01: key = Key( Key::home ); return true;
			case 0x03: key = Key( Key::cancel ); return true;
			case 0x04: key = Key( Key::endOfFile ); return true;
			case 0x05: key = Key( Key::end ); return true;
			case 0x08: key = Key( Key::backspace ); return true;
			case 0x09: key = Key( Key::tab ); return true;
			case 0x0a:
			case 0x0d: key = Key( Key::enter ); return true;
			case 0x0b: key = Key( Key::killToEnd ); return true;
			case 0x15: key = Key( Key::killToStart ); return true;
			case 0x7f: key = Key( Key::backspace ); return true;
			default:
				if( ch < 0x20 )
					continue;
				repeatableText = true;
				break;
		}
		if( repeatableText ) {
			wxString text;
			const int repeat = event.wRepeatCount > 0 ? event.wRepeatCount : 1;
			for( int i = 0; i < repeat; i++ )
				text += ch;
			key = Key( Key::character, text );
			return true;
		}
	}
}

bool CShellLineEditor::ReadLine( const wxString& prompt, wxString& line ) {
	line.clear();
	HANDLE input = GetStdHandle( STD_INPUT_HANDLE );
	HANDLE output = GetStdHandle( STD_OUTPUT_HANDLE );
	if( input == NULL || input == INVALID_HANDLE_VALUE || output == NULL || output == INVALID_HANDLE_VALUE )
		return false;
	DWORD oldMode = 0;
	if( !GetConsoleMode( input, &oldMode ) )
		return false;
	const DWORD rawMode = oldMode & ~( ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT );
	if( !SetConsoleMode( input, rawMode ) )
		return false;
	struct CConsoleModeRestore {
		HANDLE handle;
		DWORD mode;
		~CConsoleModeRestore() { SetConsoleMode( handle, mode ); }
	} restore = { input, oldMode };

	m_inputHandle = (void*) input;
	m_outputHandle = (void*) output;
	m_prompt = prompt;
	m_buffer.clear();
	m_cursor = 0;
	m_historyPos = m_history.GetCount();
	m_historyDraft.clear();
	WriteOut( m_prompt );
	m_lastWidth = DisplayWidth( m_prompt );

	for( ;; ) {
		Key key;
		if( !ReadKey( key ) ) {
			WriteOut( wxT("\r\n") );
			return false;
		}
		switch( key.kind ) {
			case Key::character:
				Insert( key.text );
				Redraw();
				break;
			case Key::enter:
				WriteOut( wxT("\r\n") );
				line = m_buffer;
				Remember( line );
				return true;
			case Key::tab:
				Complete();
				break;
			case Key::backspace:
				Backspace();
				Redraw();
				break;
			case Key::remove:
				Delete();
				Redraw();
				break;
			case Key::left:
				MoveLeft();
				Redraw();
				break;
			case Key::right:
				MoveRight();
				Redraw();
				break;
			case Key::up:
				HistoryPrevious();
				Redraw();
				break;
			case Key::down:
				HistoryNext();
				Redraw();
				break;
			case Key::home:
				MoveHome();
				Redraw();
				break;
			case Key::end:
				MoveEnd();
				Redraw();
				break;
			case Key::cancel:
				WriteOut( wxT("^C\r\n") );
				line.clear();
				m_lastWidth = 0;
				return true;
			case Key::endOfFile:
				if( !m_buffer.empty() && m_cursor < m_buffer.length() ) {
					Delete();
					Redraw();
				}
				else {
					WriteOut( wxT("\r\n") );
					return false;
				}
				break;
			case Key::killToEnd:
				KillToEnd();
				Redraw();
				break;
			case Key::killToStart:
				KillToStart();
				Redraw();
				break;
			default:
				break;
		}
	}
}

#else

namespace {

bool ReadByte( unsigned char& value ) {
	for( ;; ) {
		ssize_t n = read( STDIN_FILENO, &value, 1 );
		if( n == 1 )
			return true;
		if( n < 0 && errno == EINTR )
			continue;
		return false;
	}
}

} // namespace

bool CShellLineEditor::ReadKey( Key& key ) {
	unsigned char first = 0;
	if( !ReadByte( first ) )
		return false;

	if( first == 0x1b ) {
		// a lone escape key must not block the shell waiting for more bytes
		// (the terminal is in noncanonical mode, so use a short select)
		fd_set set;
		FD_ZERO( &set );
		FD_SET( STDIN_FILENO, &set );
		struct timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 50000;
		if( select( STDIN_FILENO + 1, &set, NULL, NULL, &timeout ) <= 0 ) {
			key = Key( Key::ignore );
			return true;
		}
		unsigned char next = 0;
		if( !ReadByte( next ) ) {
			key = Key( Key::ignore );
			return true;
		}
		if( next == 'O' ) {
			unsigned char code = 0;
			if( !ReadByte( code ) )
				return false;
			switch( code ) {
				case 'H': key = Key( Key::home ); break;
				case 'F': key = Key( Key::end ); break;
				case 'A': key = Key( Key::up ); break;
				case 'B': key = Key( Key::down ); break;
				case 'C': key = Key( Key::right ); break;
				case 'D': key = Key( Key::left ); break;
				default: key = Key( Key::ignore ); break;
			}
			return true;
		}
		if( next != '[' ) {
			key = Key( Key::ignore );
			return true;
		}
		std::string params;
		unsigned char final = 0;
		for( ;; ) {
			if( !ReadByte( final ) )
				return false;
			if( final >= 0x40 && final <= 0x7e )
				break;
			if( params.length() < 16 )
				params += (char) final;
		}
		switch( final ) {
			case 'A': key = Key( Key::up ); break;
			case 'B': key = Key( Key::down ); break;
			case 'C': key = Key( Key::right ); break;
			case 'D': key = Key( Key::left ); break;
			case 'H': key = Key( Key::home ); break;
			case 'F': key = Key( Key::end ); break;
			case '~':
				if( params == "1" || params == "7" )
					key = Key( Key::home );
				else if( params == "4" || params == "8" )
					key = Key( Key::end );
				else if( params == "3" )
					key = Key( Key::remove );
				else
					key = Key( Key::ignore );
				break;
			default:
				key = Key( Key::ignore );
				break;
		}
		return true;
	}

	switch( first ) {
		case 0x01: key = Key( Key::home ); return true;
		case 0x03: key = Key( Key::cancel ); return true;
		case 0x04: key = Key( Key::endOfFile ); return true;
		case 0x05: key = Key( Key::end ); return true;
		case 0x08:
		case 0x7f: key = Key( Key::backspace ); return true;
		case 0x09: key = Key( Key::tab ); return true;
		case 0x0a:
		case 0x0d: key = Key( Key::enter ); return true;
		case 0x0b: key = Key( Key::killToEnd ); return true;
		case 0x15: key = Key( Key::killToStart ); return true;
		case 0x0c: key = Key( Key::clearScreen ); return true;
		default: break;
	}
	if( first < 0x20 ) {
		key = Key( Key::ignore );
		return true;
	}
	if( first < 0x80 ) {
		wxString text;
		text += wxUniChar( first );
		key = Key( Key::character, text );
		return true;
	}

	// decode one UTF-8 sequence: an accent or a non-Latin name typed at the
	// prompt arrives as several bytes and must become one wxString character
	int extra = 0;
	if( ( first & 0xe0 ) == 0xc0 )
		extra = 1;
	else if( ( first & 0xf0 ) == 0xe0 )
		extra = 2;
	else if( ( first & 0xf8 ) == 0xf0 )
		extra = 3;
	else {
		key = Key( Key::ignore );
		return true;
	}
	std::string bytes( 1, (char) first );
	for( int i = 0; i < extra; i++ ) {
		unsigned char next = 0;
		if( !ReadByte( next ) )
			return false;
		if( ( next & 0xc0 ) != 0x80 ) {
			key = Key( Key::ignore );
			return true;
		}
		bytes += (char) next;
	}
	const wxString text = wxString::FromUTF8( bytes.data(), bytes.size() );
	if( text.empty() )
		key = Key( Key::ignore );
	else
		key = Key( Key::character, text );
	return true;
}

bool CShellLineEditor::ReadLine( const wxString& prompt, wxString& line ) {
	line.clear();
	struct termios oldSettings;
	if( tcgetattr( STDIN_FILENO, &oldSettings ) != 0 )
		return false;
	struct termios newSettings = oldSettings;
	newSettings.c_lflag &= ~( ICANON | ECHO | ISIG | IEXTEN );
	newSettings.c_iflag &= ~( IXON | ICRNL );
	newSettings.c_cc[VMIN] = 1;
	newSettings.c_cc[VTIME] = 0;
	if( tcsetattr( STDIN_FILENO, TCSANOW, &newSettings ) != 0 )
		return false;
	struct CTermiosRestore {
		struct termios settings;
		~CTermiosRestore() { tcsetattr( STDIN_FILENO, TCSANOW, &settings ); }
	} restore = { oldSettings };

	m_prompt = prompt;
	m_buffer.clear();
	m_cursor = 0;
	m_historyPos = m_history.GetCount();
	m_historyDraft.clear();
	WriteOut( m_prompt );
	m_lastWidth = DisplayWidth( m_prompt );

	for( ;; ) {
		Key key;
		if( !ReadKey( key ) ) {
			WriteOut( wxT("\r\n") );
			return false;
		}
		switch( key.kind ) {
			case Key::character:
				Insert( key.text );
				Redraw();
				break;
			case Key::enter:
				WriteOut( wxT("\r\n") );
				line = m_buffer;
				Remember( line );
				return true;
			case Key::tab:
				Complete();
				break;
			case Key::backspace:
				Backspace();
				Redraw();
				break;
			case Key::remove:
				Delete();
				Redraw();
				break;
			case Key::left:
				MoveLeft();
				Redraw();
				break;
			case Key::right:
				MoveRight();
				Redraw();
				break;
			case Key::up:
				HistoryPrevious();
				Redraw();
				break;
			case Key::down:
				HistoryNext();
				Redraw();
				break;
			case Key::home:
				MoveHome();
				Redraw();
				break;
			case Key::end:
				MoveEnd();
				Redraw();
				break;
			case Key::cancel:
				WriteOut( wxT("^C\r\n") );
				line.clear();
				m_lastWidth = 0;
				return true;
			case Key::endOfFile:
				if( !m_buffer.empty() && m_cursor < m_buffer.length() ) {
					Delete();
					Redraw();
				}
				else {
					WriteOut( wxT("\r\n") );
					return false;
				}
				break;
			case Key::killToEnd:
				KillToEnd();
				Redraw();
				break;
			case Key::killToStart:
				KillToStart();
				Redraw();
				break;
			case Key::clearScreen:
				WriteOut( wxT("\x1b[2J\x1b[H") );
				m_lastWidth = 0;
				Redraw();
				break;
			default:
				break;
		}
	}
}

#endif

