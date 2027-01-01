MODULE RoboWin;
(* Windows helpers for RoboCopyOberon: files, INI files, processes, time, folder picker. *)

	IMPORT SYSTEM, WinApi, Strings, RoboShell;

	CONST
		invalid = -1;
		createNoWindow = {27}; queryLimited = {12};
		cp = 260;

	TYPE
		Path* = ARRAY 512 OF CHAR;
		Line* = ARRAY 8192 OF CHAR;
		Name* = ARRAY 64 OF CHAR;
		NameList* = POINTER TO ARRAY OF Name;


	(* strings *)

	PROCEDURE Trim* (VAR s: ARRAY OF CHAR);
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE (s[i] # 0X) & (s[i] <= " ") DO INC(i) END;
		j := 0; WHILE s[i] # 0X DO s[j] := s[i]; INC(i); INC(j) END;
		WHILE (j > 0) & (s[j - 1] <= " ") DO DEC(j) END;
		s[j] := 0X
	END Trim;

	PROCEDURE Append* (VAR s: ARRAY OF CHAR; IN t: ARRAY OF CHAR);
		VAR i, j: INTEGER;
	BEGIN
		i := LEN(s$); j := 0;
		WHILE (t[j] # 0X) & (i < LEN(s) - 1) DO s[i] := t[j]; INC(i); INC(j) END;
		s[i] := 0X
	END Append;

	PROCEDURE AppendInt* (VAR s: ARRAY OF CHAR; x: LONGINT);
		VAR t: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, t); Append(s, t)
	END AppendInt;


	(* environment and time *)

	PROCEDURE GetEnv* (name: ARRAY OF CHAR; OUT val: ARRAY OF CHAR);
		VAR n: INTEGER;
	BEGIN
		n := WinApi.GetEnvironmentVariableW(name, val, LEN(val));
		IF (n <= 0) OR (n >= LEN(val)) THEN val[0] := 0X END
	END GetEnv;

	PROCEDURE FormatTime (IN t: WinApi.SYSTEMTIME; OUT s: ARRAY OF CHAR);
		PROCEDURE Put (x, w: INTEGER; sep: ARRAY OF CHAR);
			VAR n: ARRAY 16 OF CHAR;
		BEGIN
			Strings.IntToStringForm(x, Strings.decimal, w, "0", FALSE, n); Append(s, n); Append(s, sep)
		END Put;
	BEGIN
		s[0] := 0X;
		Put(t.wYear, 4, "-"); Put(t.wMonth, 2, "-"); Put(t.wDay, 2, " ");
		Put(t.wHour, 2, ":"); Put(t.wMinute, 2, ":"); Put(t.wSecond, 2, "")
	END FormatTime;

	PROCEDURE Now* (OUT s: ARRAY OF CHAR);
		VAR t: WinApi.SYSTEMTIME;
	BEGIN
		WinApi.GetLocalTime(t); FormatTime(t, s)
	END Now;


	(* files *)

	PROCEDURE Exists* (path: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN WinApi.GetFileAttributesW(path) # invalid
	END Exists;

	PROCEDURE Delete* (path: ARRAY OF CHAR);
		VAR res: INTEGER;
	BEGIN
		res := WinApi.DeleteFileW(path)
	END Delete;

	PROCEDURE MakeDirs* (path: ARRAY OF CHAR);
		VAR i, res: INTEGER; p: Path;
	BEGIN
		i := 0;
		WHILE path[i] # 0X DO
			IF (path[i] = "\") & (i > 2) THEN p[i] := 0X; res := WinApi.CreateDirectoryW(p, NIL) END;
			p[i] := path[i]; INC(i)
		END;
		p[i] := 0X; res := WinApi.CreateDirectoryW(p, NIL)
	END MakeDirs;

	PROCEDURE RemoveDir* (path: ARRAY OF CHAR);	(* removes an empty directory only *)
		VAR res: INTEGER;
	BEGIN
		res := WinApi.RemoveDirectoryW(path)
	END RemoveDir;

	PROCEDURE ModifiedTime* (path: ARRAY OF CHAR; OUT s: ARRAY OF CHAR);
		VAR h, res: INTEGER; fd: WinApi.WIN32_FIND_DATAW; ft: WinApi.FILETIME; st: WinApi.SYSTEMTIME;
	BEGIN
		s[0] := 0X; h := WinApi.FindFirstFileW(path, fd);
		IF h # invalid THEN
			res := WinApi.FindClose(h);
			res := WinApi.FileTimeToLocalFileTime(fd.ftLastWriteTime, ft);
			res := WinApi.FileTimeToSystemTime(ft, st); FormatTime(st, s)
		END
	END ModifiedTime;

	PROCEDURE ListDirs* (path: ARRAY OF CHAR; OUT list: NameList; OUT n: INTEGER);	(* sorted by name *)
		VAR h, res, i, j: INTEGER; fd: WinApi.WIN32_FIND_DATAW; p: Path; old: NameList; x: Name;
	BEGIN
		NEW(list, 32); n := 0; p := path + "\*";
		h := WinApi.FindFirstFileW(p, fd);
		IF h # invalid THEN
			REPEAT
				IF (4 IN fd.dwFileAttributes) & (fd.cFileName[0] # ".") THEN
					IF n = LEN(list) THEN
						old := list; NEW(list, 2 * n); FOR i := 0 TO n - 1 DO list[i] := old[i] END
					END;
					i := 0;
					WHILE (i < LEN(x) - 1) & (fd.cFileName[i] # 0X) DO x[i] := fd.cFileName[i]; INC(i) END;
					IF fd.cFileName[i] = 0X THEN
						x[i] := 0X; j := n;
						WHILE (j > 0) & (list[j - 1] > x) DO list[j] := list[j - 1]; DEC(j) END;
						list[j] := x; INC(n)
					END
				END;
				res := WinApi.FindNextFileW(h, fd)
			UNTIL res = 0;
			res := WinApi.FindClose(h)
		END
	END ListDirs;

	(* Read up to LEN(buf) bytes at pos. Other processes may keep writing the file. *)
	PROCEDURE ReadAt* (path: ARRAY OF CHAR; pos: LONGINT; VAR buf: ARRAY OF BYTE; OUT n: INTEGER; OUT size: LONGINT; OUT ok: BOOLEAN);
		VAR h, res: INTEGER;
	BEGIN
		n := 0; size := 0; ok := FALSE;
		h := WinApi.CreateFileW(path, {31}, {0, 1, 2}, NIL, 3, {}, 0);
		IF h # invalid THEN
			res := WinApi.GetFileSizeEx(h, size);
			IF (res # 0) & (pos <= size) & (WinApi.SetFilePointerEx(h, pos, NIL, 0) # 0) THEN
				ok := WinApi.ReadFile(h, SYSTEM.ADR(buf), LEN(buf), n, NIL) # 0
			END;
			res := WinApi.CloseHandle(h)
		END
	END ReadAt;

	PROCEDURE WriteBytes (path: ARRAY OF CHAR; VAR buf: ARRAY OF BYTE; len: INTEGER; OUT ok: BOOLEAN);
		VAR h, n, res: INTEGER;
	BEGIN
		ok := FALSE; n := 0;
		h := WinApi.CreateFileW(path, {30}, {0}, NIL, 2, {}, 0);
		IF h # invalid THEN
			ok := (WinApi.WriteFile(h, SYSTEM.ADR(buf), len, n, NIL) # 0) & (n = len);
			res := WinApi.CloseHandle(h)
		END
	END WriteBytes;

	PROCEDURE WriteUtf8* (path: ARRAY OF CHAR; IN s: ARRAY OF CHAR; OUT ok: BOOLEAN);
		VAR b: POINTER TO ARRAY OF BYTE; i, n, c: INTEGER;
		PROCEDURE Put (x: INTEGER);
		BEGIN
			IF x > 127 THEN DEC(x, 256) END; b[n] := SHORT(SHORT(x)); INC(n)
		END Put;
	BEGIN
		NEW(b, 4 * LEN(s$) + 4); i := 0; n := 0;
		WHILE s[i] # 0X DO
			c := ORD(s[i]); INC(i);
			IF (c >= 0D800H) & (c < 0DC00H) & (ORD(s[i]) >= 0DC00H) & (ORD(s[i]) < 0E000H) THEN
				c := 10000H + (c - 0D800H) * 400H + ORD(s[i]) - 0DC00H; INC(i);
				Put(240 + c DIV 40000H); Put(128 + c DIV 1000H MOD 64); Put(128 + c DIV 64 MOD 64); Put(128 + c MOD 64)
			ELSIF c >= 800H THEN Put(224 + c DIV 1000H); Put(128 + c DIV 64 MOD 64); Put(128 + c MOD 64)
			ELSIF c >= 80H THEN Put(192 + c DIV 64); Put(128 + c MOD 64)
			ELSE Put(c)
			END
		END;
		WriteBytes(path, b, n, ok)
	END WriteUtf8;


	(* INI files; created as UTF-16 so that Unicode paths survive *)

	PROCEDURE IniCreate* (file: ARRAY OF CHAR);
		VAR b: ARRAY 2 OF BYTE; ok: BOOLEAN;
	BEGIN
		IF ~Exists(file) THEN b[0] := -1; b[1] := -2; WriteBytes(file, b, 2, ok) END
	END IniCreate;

	PROCEDURE IniGet* (file, sec, key, def: ARRAY OF CHAR; OUT val: ARRAY OF CHAR);
		VAR res: INTEGER;
	BEGIN
		res := WinApi.GetPrivateProfileStringW(sec, key, def, val, LEN(val), file)
	END IniGet;

	PROCEDURE IniGetInt* (file, sec, key: ARRAY OF CHAR; def: INTEGER): INTEGER;
		VAR s: ARRAY 32 OF CHAR; x, res: INTEGER;
	BEGIN
		IniGet(file, sec, key, "", s); Strings.StringToInt(s, x, res);
		IF res # 0 THEN x := def END;
		RETURN x
	END IniGetInt;

	PROCEDURE IniSet* (file, sec, key, val: ARRAY OF CHAR; VAR ok: BOOLEAN);
	BEGIN
		IF WinApi.WritePrivateProfileStringW(sec, key, val, file) = 0 THEN ok := FALSE END
	END IniSet;

	PROCEDURE IniSetInt* (file, sec, key: ARRAY OF CHAR; val: INTEGER; VAR ok: BOOLEAN);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(val, s); IniSet(file, sec, key, s, ok)
	END IniSetInt;


	(* processes *)

	(* BlackBox is a 32-bit program: "Sysnative" reaches the real 64-bit System32. *)
	PROCEDURE SystemDir* (OUT dir: ARRAY OF CHAR);
		VAR root, p: Path;
	BEGIN
		GetEnv("SystemRoot", root); p := root + "\Sysnative\cmd.exe";
		IF Exists(p) THEN dir := root + "\Sysnative" ELSE dir := root + "\System32" END
	END SystemDir;

	PROCEDURE ToLong (IN t: WinApi.FILETIME): LONGINT;
		VAR lo: LONGINT;
	BEGIN
		lo := t.dwLowDateTime; IF lo < 0 THEN lo := lo + 100000000L END;
		RETURN t.dwHighDateTime * 100000000L + lo
	END ToLong;

	(* Start a hidden process. waitMs = 0: let it run on its own, even after we exit. *)
	PROCEDURE Run* (IN cmd: ARRAY OF CHAR; waitMs: INTEGER; OUT pid: INTEGER; OUT start: LONGINT; OUT ok: BOOLEAN);
		VAR si: WinApi.STARTUPINFOW; pi: WinApi.PROCESS_INFORMATION; c, e, k, u: WinApi.FILETIME;
			line: POINTER TO ARRAY OF CHAR; res: INTEGER;
	BEGIN
		pid := 0; start := 0; NEW(line, LEN(cmd$) + 1); line^ := cmd$;	(* CreateProcessW may write to it *)
		res := WinApi.GetTickCount();
		si.cb := SIZE(WinApi.STARTUPINFOW); si.lpReserved := NIL; si.lpDesktop := NIL; si.lpTitle := NIL;
		si.dwFlags := {}; si.wShowWindow := 0; si.cbReserved2 := 0; si.lpReserved2 := NIL;
		si.hStdInput := 0; si.hStdOutput := 0; si.hStdError := 0;
		ok := WinApi.CreateProcessW(NIL, line^, NIL, NIL, 0, createNoWindow, 0, NIL, si, pi) # 0;
		IF ok THEN
			pid := pi.dwProcessId;
			IF WinApi.GetProcessTimes(pi.hProcess, c, e, k, u) # 0 THEN start := ToLong(c) END;
			IF waitMs > 0 THEN res := WinApi.WaitForSingleObject(pi.hProcess, waitMs) END;
			res := WinApi.CloseHandle(pi.hThread); res := WinApi.CloseHandle(pi.hProcess)
		END
	END Run;

	(* The creation time guards against Windows reusing the process id. *)
	PROCEDURE Alive* (pid: INTEGER; start: LONGINT): BOOLEAN;
		VAR h, res: INTEGER; c, e, k, u: WinApi.FILETIME; alive: BOOLEAN;
	BEGIN
		alive := FALSE;
		IF (pid # 0) & (start # 0) THEN
			h := WinApi.OpenProcess(queryLimited, 0, pid);
			IF h # 0 THEN
				IF WinApi.GetProcessTimes(h, c, e, k, u) # 0 THEN
					alive := (ToLong(c) = start) & (ToLong(e) = 0)
				END;
				res := WinApi.CloseHandle(h)
			END
		END;
		RETURN alive
	END Alive;

	PROCEDURE KillTree* (pid: INTEGER; start: LONGINT);
		VAR cmd: Path; dir: Path; p: INTEGER; s: LONGINT; ok: BOOLEAN;
	BEGIN
		IF Alive(pid, start) THEN
			SystemDir(dir); cmd := '"' + dir + '\taskkill.exe" /T /F /PID '; AppendInt(cmd, pid);
			Run(cmd, 5000, p, s, ok)
		END
	END KillTree;

	PROCEDURE Sleep* (ms: INTEGER);
	BEGIN
		WinApi.Sleep(ms)
	END Sleep;


	(* user interface *)

	PROCEDURE ChooseFolder* (title: ARRAY OF CHAR; VAR path: ARRAY OF CHAR; OUT ok: BOOLEAN);
		VAR bi: RoboShell.BrowseInfo; name, res: ARRAY cp OF CHAR; pidl: INTEGER;
	BEGIN
		ok := FALSE;
		bi.owner := WinApi.GetActiveWindow(); bi.root := 0;
		bi.display := SYSTEM.VAL(WinApi.PtrWSTR, SYSTEM.ADR(name)); bi.title := SYSTEM.VAL(WinApi.PtrWSTR, SYSTEM.ADR(title));
		bi.flags := 41H; bi.callback := 0; bi.param := 0; bi.image := 0;
		pidl := RoboShell.SHBrowseForFolderW(bi);
		IF pidl # 0 THEN
			ok := (RoboShell.SHGetPathFromIDListW(pidl, res) # 0) & (LEN(res$) < LEN(path));
			RoboShell.CoTaskMemFree(pidl);
			IF ok THEN path := res$ END
		END
	END ChooseFolder;

END RoboWin.
