MODULE RoboShell ["SHELL32.dll"];
(* Shell functions missing from WinApi. Interface module: declarations only. *)

	IMPORT WinApi;

	TYPE
		BrowseInfo* = RECORD [untagged]
			owner*, root*: INTEGER;
			display*, title*: WinApi.PtrWSTR;
			flags*, callback*, param*, image*: INTEGER
		END;

	PROCEDURE SHBrowseForFolderW* (VAR bi: BrowseInfo): INTEGER;
	PROCEDURE SHGetPathFromIDListW* (pidl: INTEGER; path: WinApi.PtrWSTR): INTEGER;
	PROCEDURE CoTaskMemFree* ["OLE32.dll", "CoTaskMemFree"] (p: INTEGER);

END RoboShell.
