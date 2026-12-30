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

#ifndef _SHELL_EDITOR_H_
#define _SHELL_EDITOR_H_

#include <functional>
#include "wx/arrstr.h"

#include "wx/string.h"

// Interactive single line reader for the command line shell. It supports
// cursor movement, command history and caller supplied tab completion. It is
// used only when stdin and stdout are terminals: redirected input keeps using
// plain std::getline so scripted shell sessions stay unchanged.
class CShellLineEditor {
public:
	// returns the complete input lines matching the given line for tab
	// completion (an empty vector when there is nothing to complete)
	typedef std::function<wxArrayString( const wxString& line )> CompletionFunc;

	explicit CShellLineEditor( CompletionFunc completion );

	// reads one line without its newline; returns false at end of input
	bool ReadLine( const wxString& prompt, wxString& line );

private:
	struct Key {
		enum Kind {
			character,
			enter,
			tab,
			backspace,
			remove,
			left,
			right,
			up,
			down,
			home,
			end,
			cancel,
			endOfFile,
			killToEnd,
			killToStart,
			clearScreen,
			refresh,
			ignore
		};
		Kind kind;
		wxString text;
		Key( Kind k = ignore, const wxString& t = wxString() ) : kind( k ), text( t ) {}
	};

	void Insert( const wxString& text );
	void Backspace();
	void Delete();
	void MoveLeft();
	void MoveRight();
	void MoveHome();
	void MoveEnd();
	void KillToStart();
	void KillToEnd();
	void HistoryPrevious();
	void HistoryNext();
	void Remember( const wxString& line );
	void Complete();
	void Redraw();
	void ShowCompletions( const wxArrayString& candidates );

	bool ReadKey( Key& key );
	void WriteOut( const wxString& text );
	int DisplayWidth( const wxString& text ) const;
	int TerminalWidth() const;

	CompletionFunc m_completion;
	wxArrayString m_history;
	size_t m_historyPos;
	wxString m_historyDraft;

	wxString m_prompt;
	wxString m_buffer;
	size_t m_cursor;
	int m_lastWidth;
	int m_lastTermWidth;
	int m_viewStart;	// first visible cell of prompt + buffer
#ifdef _WIN32
	void* m_inputHandle;
	void* m_outputHandle;
#endif
};

#endif

