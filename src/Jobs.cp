MODULE RoboJobs;
(* Job model, ported from RoboJob.pas of RoboCopyUI. Each job owns a folder:
		job.ini				definition and last run state
		job.cmd			generated launcher: robocopy, then write the exit code
		robocopy.log	robocopy's own UTF-16 log
		job.exit			exit code, written when robocopy ends
	Robocopy runs as an independent process, so a job survives this program and can be picked up again. *)

	IMPORT Strings, RoboWin;

	CONST
		(* status *)
		new* = 0; running* = 1; success* = 2; notes* = 3; withErrors* = 4; failed* = 5; cancelled* = 6; interrupted* = 7;
		(* subfolder mode *)
		topOnly* = 0; subdirs* = 1; emptyToo* = 2; mirror* = 3;
		(* move mode *)
		copy* = 0; moveFiles* = 1; moveAll* = 2;
		codeRunning = -999; codeCancelled = -1;
		(* results of Start *)
		ok* = 0; missingPath* = 1; samePath* = 2; alreadyRunning* = 3; cannotWrite* = 4; cannotLaunch* = 5; badPath* = 6;

	TYPE
		String* = ARRAY 256 OF CHAR;
		Options* = RECORD
			mode*, move*: INTEGER;
			restartable*, backup*, copyAll*, excludeOlder*, excludeJunctions*, noProgress*, bytes*, monitor*: BOOLEAN;
			monChanges*, monMinutes*, threads*, retries*, wait*: INTEGER;
			excludeDirs*, excludeFiles*, extra*: String	(* exclude lists are separated by "|" *)
		END;
		Job* = POINTER TO RECORD
			id-: RoboWin.Name;
			dir-: RoboWin.Path;
			name*, source*, dest*: String;
			opt*: Options;
			status-, exitCode-: INTEGER;
			started-, finished-: ARRAY 32 OF CHAR;
			pid: INTEGER;
			startTime: LONGINT
		END;

	VAR
		root-: RoboWin.Path;
		jobs-: POINTER TO ARRAY OF Job;
		count-: INTEGER;


	PROCEDURE SetDefaults* (OUT o: Options);
	BEGIN
		o.mode := emptyToo; o.move := copy;
		o.restartable := FALSE; o.backup := FALSE; o.copyAll := FALSE; o.excludeOlder := FALSE;
		o.excludeJunctions := FALSE; o.noProgress := TRUE; o.bytes := FALSE; o.monitor := FALSE;
		o.monChanges := 1; o.monMinutes := 1; o.threads := 8; o.retries := 3; o.wait := 5;
		o.excludeDirs := ""; o.excludeFiles := ""; o.extra := ""
	END SetDefaults;


	(* command line *)

	PROCEDURE Add (VAR s: ARRAY OF CHAR; IN t: ARRAY OF CHAR);
	BEGIN
		IF s[0] # 0X THEN RoboWin.Append(s, " ") END; RoboWin.Append(s, t)
	END Add;

	PROCEDURE AddNum (VAR s: ARRAY OF CHAR; IN t: ARRAY OF CHAR; x: INTEGER);
	BEGIN
		Add(s, t); RoboWin.AppendInt(s, x)
	END AddNum;

	(* Quote a path. A backslash before the closing quote would escape the quote, so "D:\x\" becomes "D:\x"
		and a drive root "D:\" becomes "D:\.". *)
	PROCEDURE Quote* (IN path: ARRAY OF CHAR; OUT q: ARRAY OF CHAR);
		VAR p: RoboWin.Path; n: INTEGER;
	BEGIN
		p := path$; RoboWin.Trim(p); n := LEN(p$);
		WHILE (n > 3) & (p[n - 1] = "\") DO DEC(n); p[n] := 0X END;
		IF (n > 0) & (p[n - 1] = "\") THEN RoboWin.Append(p, ".") END;
		q := '"' + p + '"'
	END Quote;

	PROCEDURE AddList (VAR s: ARRAY OF CHAR; IN switch, list: ARRAY OF CHAR);
		VAR i, j: INTEGER; item: String; q: RoboWin.Path;
	BEGIN
		i := 0;
		WHILE list[i] # 0X DO
			j := 0;
			WHILE (list[i] # 0X) & (list[i] # "|") DO item[j] := list[i]; INC(i); INC(j) END;
			item[j] := 0X; RoboWin.Trim(item);
			IF item # "" THEN Quote(item, q); Add(s, switch); Add(s, q) END;
			IF list[i] = "|" THEN INC(i) END
		END
	END AddList;

	PROCEDURE BuildArgs* (IN o: Options; OUT s: ARRAY OF CHAR);
		VAR x: String;
	BEGIN
		s[0] := 0X;
		CASE o.mode OF
		| subdirs: Add(s, "/S")
		| emptyToo: Add(s, "/E")
		| mirror: Add(s, "/MIR")
		ELSE
		END;
		IF o.move = moveAll THEN Add(s, "/MOVE") ELSIF o.move = moveFiles THEN Add(s, "/MOV") END;
		IF o.restartable THEN Add(s, "/Z") END;
		IF o.backup THEN Add(s, "/B") END;
		IF o.copyAll THEN Add(s, "/COPYALL") END;
		IF o.excludeOlder THEN Add(s, "/XO") END;
		IF o.excludeJunctions THEN Add(s, "/XJ") END;
		IF o.threads > 0 THEN AddNum(s, "/MT:", o.threads) END;
		IF o.retries >= 0 THEN AddNum(s, "/R:", o.retries) END;
		IF o.wait >= 0 THEN AddNum(s, "/W:", o.wait) END;
		IF o.bytes THEN Add(s, "/BYTES") END;
		IF o.noProgress THEN Add(s, "/NP") END;
		IF o.monitor THEN
			IF o.monChanges > 0 THEN AddNum(s, "/MON:", o.monChanges) END;
			IF o.monMinutes > 0 THEN AddNum(s, "/MOT:", o.monMinutes) END;
			IF (o.monChanges <= 0) & (o.monMinutes <= 0) THEN Add(s, "/MOT:1") END
		END;
		AddList(s, "/XD", o.excludeDirs); AddList(s, "/XF", o.excludeFiles);
		x := o.extra; RoboWin.Trim(x); IF x # "" THEN Add(s, x) END
	END BuildArgs;

	PROCEDURE BuildCommand* (IN source, dest: ARRAY OF CHAR; IN o: Options; OUT s: ARRAY OF CHAR);
		VAR q: RoboWin.Path; args: RoboWin.Line;
	BEGIN
		s := "robocopy"; Quote(source, q); Add(s, q); Quote(dest, q); Add(s, q);
		BuildArgs(o, args); Add(s, args)
	END BuildCommand;


	(* texts *)

	PROCEDURE StatusText* (j: Job; OUT s: ARRAY OF CHAR);
	BEGIN
		CASE j.status OF
		| new: s := "Not started"
		| running: IF j.opt.monitor THEN s := "Watching" ELSE s := "Running" END
		| success: s := "Success"
		| notes: s := "Completed (notes)"
		| withErrors: s := "Completed with errors"
		| failed: s := "Failed"
		| cancelled: s := "Cancelled"
		| interrupted: s := "Interrupted"
		END
	END StatusText;

	PROCEDURE CodeToStatus* (code: INTEGER): INTEGER;
		VAR s: INTEGER;
	BEGIN
		IF code = codeCancelled THEN s := cancelled
		ELSIF (code = 0) OR (code = 1) THEN s := success
		ELSIF (code > 1) & (code < 8) THEN s := notes
		ELSIF (code >= 8) & (code < 16) THEN s := withErrors
		ELSE s := failed
		END;
		RETURN s
	END CodeToStatus;

	PROCEDURE Explain* (code: INTEGER; OUT s: ARRAY OF CHAR);	(* the exit code is a bit mask *)
		PROCEDURE Part (bit: INTEGER; t: ARRAY OF CHAR);
		BEGIN
			IF bit IN BITS(code) THEN
				IF s[0] # 0X THEN RoboWin.Append(s, "; ") END; RoboWin.Append(s, t)
			END
		END Part;
	BEGIN
		s[0] := 0X;
		IF code = codeCancelled THEN s := "Stopped by the user before it finished."
		ELSIF code < 0 THEN	(* running or never started *)
		ELSIF code = 0 THEN s := "Nothing needed copying: source and destination were already in sync."
		ELSIF code >= 16 THEN s := "Fatal error: robocopy could not run (bad path, access denied or invalid options). See the end of the log."
		ELSE
			Part(0, "files were copied");
			Part(1, "the destination has extra files or folders");
			Part(2, "some items were mismatched (same name, different type)");
			Part(3, "some items could NOT be copied, look for ERROR lines");
			s[0] := Strings.Upper(s[0]); RoboWin.Append(s, ".")
		END
	END Explain;

	(* From a summary line such as "   Files :   10   3 ..." return the col-th number
		(Total=1, Copied=2, Skipped=3, Mismatch=4, FAILED=5, Extras=6), or -1. *)
	PROCEDURE SummaryColumn* (IN line, label: ARRAY OF CHAR; col: INTEGER): LONGINT;
		VAR i, k: INTEGER; x: LONGINT; number: BOOLEAN;
	BEGIN
		i := 0; WHILE (line[i] # 0X) & (line[i] <= " ") DO INC(i) END;
		k := 0; WHILE (label[k] # 0X) & (line[i] = label[k]) DO INC(i); INC(k) END;
		IF label[k] # 0X THEN RETURN -1 END;
		k := 0;
		LOOP
			WHILE (line[i] # 0X) & (line[i] <= " ") DO INC(i) END;
			IF line[i] = 0X THEN RETURN -1 END;
			x := 0; number := TRUE;
			WHILE line[i] > " " DO
				IF (line[i] >= "0") & (line[i] <= "9") THEN x := 10 * x + ORD(line[i]) - ORD("0")
				ELSIF line[i] # "," THEN number := FALSE
				END;
				INC(i)
			END;
			IF number THEN INC(k); IF k = col THEN RETURN x END END
		END
	END SummaryColumn;

	PROCEDURE LogFile* (j: Job; OUT p: ARRAY OF CHAR);
	BEGIN
		p := j.dir + "\robocopy.log"
	END LogFile;

	(* Counts from the summary table at the end of the log. *)
	PROCEDURE Summary* (j: Job; OUT copied, failures: LONGINT; OUT found: BOOLEAN);
		VAR b: ARRAY 6000 OF BYTE; p: RoboWin.Path; n, i, k: INTEGER; size, pos, x: LONGINT; done: BOOLEAN;
			line: ARRAY 300 OF CHAR; ch: CHAR;
	BEGIN
		copied := 0; failures := 0; found := FALSE; LogFile(j, p);
		RoboWin.ReadAt(p, 0, b, n, size, done);
		pos := size - LEN(b); IF pos < 0 THEN pos := 0 END; pos := pos - pos MOD 2;
		RoboWin.ReadAt(p, pos, b, n, size, done);
		i := 0; k := 0;
		WHILE done & (i + 1 < n) DO
			ch := CHR(b[i] MOD 256 + 256 * (b[i + 1] MOD 256)); INC(i, 2);
			IF (ch = 0DX) OR (ch = 0AX) THEN
				line[k] := 0X; k := 0;
				x := SummaryColumn(line, "Files :", 2);
				IF x >= 0 THEN copied := x; failures := SummaryColumn(line, "Files :", 5); found := TRUE END;
				x := SummaryColumn(line, "Dirs :", 5);
				IF x > 0 THEN failures := x END
			ELSIF k < LEN(line) - 1 THEN line[k] := ch; INC(k)
			END
		END
	END Summary;


	(* persistence; section and key names match RoboCopyUI *)

	PROCEDURE Save* (j: Job; OUT done: BOOLEAN);
		VAR f: RoboWin.Path; s: ARRAY 32 OF CHAR;
		PROCEDURE Bool (key: ARRAY OF CHAR; x: BOOLEAN);
		BEGIN
			IF x THEN RoboWin.IniSet(f, "Options", key, "1", done) ELSE RoboWin.IniSet(f, "Options", key, "0", done) END
		END Bool;
		PROCEDURE Int (key: ARRAY OF CHAR; x: INTEGER);
		BEGIN RoboWin.IniSetInt(f, "Options", key, x, done)
		END Int;
	BEGIN
		done := TRUE; f := j.dir + "\job.ini"; RoboWin.IniCreate(f);
		RoboWin.IniSet(f, "Job", "Name", j.name, done);
		RoboWin.IniSet(f, "Job", "Source", j.source, done);
		RoboWin.IniSet(f, "Job", "Dest", j.dest, done);
		Bool("Subdirs", j.opt.mode = subdirs); Bool("EmptySubdirs", j.opt.mode = emptyToo); Bool("Mirror", j.opt.mode = mirror);
		Bool("Move", j.opt.move = moveAll); Bool("MoveFiles", j.opt.move = moveFiles);
		Bool("Restartable", j.opt.restartable); Bool("BackupMode", j.opt.backup); Bool("CopyAll", j.opt.copyAll);
		Bool("ExcludeOlder", j.opt.excludeOlder); Bool("ExcludeJunctions", j.opt.excludeJunctions);
		Bool("NoProgress", j.opt.noProgress); Bool("Bytes", j.opt.bytes); Bool("Monitor", j.opt.monitor);
		Int("MonChanges", j.opt.monChanges); Int("MonMinutes", j.opt.monMinutes);
		Int("Threads", j.opt.threads); Int("Retries", j.opt.retries); Int("WaitSecs", j.opt.wait);
		RoboWin.IniSet(f, "Options", "ExcludeDirs", j.opt.excludeDirs, done);
		RoboWin.IniSet(f, "Options", "ExcludeFiles", j.opt.excludeFiles, done);
		RoboWin.IniSet(f, "Options", "ExtraFlags", j.opt.extra, done);
		RoboWin.IniSetInt(f, "Run", "Pid", j.pid, done);
		Strings.IntToString(j.startTime, s); RoboWin.IniSet(f, "Run", "ProcessStart", s, done);
		RoboWin.IniSet(f, "Run", "Started", j.started, done);
		RoboWin.IniSet(f, "Run", "Finished", j.finished, done);
		RoboWin.IniSetInt(f, "Run", "ExitCode", j.exitCode, done)
	END Save;

	PROCEDURE Load (j: Job);
		VAR f: RoboWin.Path; s: ARRAY 32 OF CHAR; res: INTEGER;
		PROCEDURE Bool (key: ARRAY OF CHAR; def: INTEGER): BOOLEAN;
		BEGIN RETURN RoboWin.IniGetInt(f, "Options", key, def) # 0
		END Bool;
		PROCEDURE Int (key: ARRAY OF CHAR; def: INTEGER): INTEGER;
		BEGIN RETURN RoboWin.IniGetInt(f, "Options", key, def)
		END Int;
	BEGIN
		f := j.dir + "\job.ini"; SetDefaults(j.opt);
		RoboWin.IniGet(f, "Job", "Name", j.id, j.name);
		RoboWin.IniGet(f, "Job", "Source", "", j.source);
		RoboWin.IniGet(f, "Job", "Dest", "", j.dest);
		IF Bool("Mirror", 0) THEN j.opt.mode := mirror
		ELSIF Bool("EmptySubdirs", 1) THEN j.opt.mode := emptyToo
		ELSIF Bool("Subdirs", 0) THEN j.opt.mode := subdirs
		ELSE j.opt.mode := topOnly
		END;
		IF Bool("Move", 0) THEN j.opt.move := moveAll ELSIF Bool("MoveFiles", 0) THEN j.opt.move := moveFiles END;
		j.opt.restartable := Bool("Restartable", 0); j.opt.backup := Bool("BackupMode", 0);
		j.opt.copyAll := Bool("CopyAll", 0); j.opt.excludeOlder := Bool("ExcludeOlder", 0);
		j.opt.excludeJunctions := Bool("ExcludeJunctions", 0); j.opt.noProgress := Bool("NoProgress", 1);
		j.opt.bytes := Bool("Bytes", 0); j.opt.monitor := Bool("Monitor", 0);
		j.opt.monChanges := Int("MonChanges", 1); j.opt.monMinutes := Int("MonMinutes", 1);
		j.opt.threads := Int("Threads", 8); j.opt.retries := Int("Retries", 3); j.opt.wait := Int("WaitSecs", 5);
		RoboWin.IniGet(f, "Options", "ExcludeDirs", "", j.opt.excludeDirs);
		RoboWin.IniGet(f, "Options", "ExcludeFiles", "", j.opt.excludeFiles);
		RoboWin.IniGet(f, "Options", "ExtraFlags", "", j.opt.extra);
		j.pid := RoboWin.IniGetInt(f, "Run", "Pid", 0);
		RoboWin.IniGet(f, "Run", "ProcessStart", "0", s); Strings.StringToLInt(s, j.startTime, res);
		IF res # 0 THEN j.startTime := 0 END;
		RoboWin.IniGet(f, "Run", "Started", "", j.started);
		RoboWin.IniGet(f, "Run", "Finished", "", j.finished);
		j.exitCode := RoboWin.IniGetInt(f, "Run", "ExitCode", codeRunning)
	END Load;


	(* running *)

	PROCEDURE ReadExit (j: Job; OUT code: INTEGER; OUT present: BOOLEAN);
		VAR b: ARRAY 32 OF BYTE; s: ARRAY 33 OF CHAR; p: RoboWin.Path; n, i, res: INTEGER; size: LONGINT; done: BOOLEAN;
	BEGIN
		present := FALSE; p := j.dir + "\job.exit"; RoboWin.ReadAt(p, 0, b, n, size, done);
		IF done & (n > 0) THEN
			FOR i := 0 TO n - 1 DO s[i] := CHR(b[i] MOD 256) END; s[n] := 0X; RoboWin.Trim(s);
			IF s # "" THEN
				present := TRUE; Strings.StringToInt(s, code, res); IF res # 0 THEN code := 16 END
			END
		END
	END ReadExit;

	PROCEDURE Query* (j: Job);	(* derive the status from disk and the process table *)
		VAR old, code: INTEGER; present, alive, done: BOOLEAN; p: RoboWin.Path;
	BEGIN
		old := j.status;
		IF j.started = "" THEN j.status := new
		ELSE
			ReadExit(j, code, present);
			IF ~present THEN
				alive := RoboWin.Alive(j.pid, j.startTime);
				IF ~alive THEN ReadExit(j, code, present) END	(* it may have ended between the two checks *)
			END;
			IF present THEN
				j.exitCode := code; j.status := CodeToStatus(code);
				IF j.finished = "" THEN p := j.dir + "\job.exit"; RoboWin.ModifiedTime(p, j.finished) END
			ELSIF alive THEN j.status := running
			ELSE
				j.status := interrupted; IF (old = running) & (j.finished = "") THEN RoboWin.Now(j.finished) END
			END;
			IF (old = running) & (j.status # running) THEN Save(j, done) END
		END
	END Query;

	(* In a batch file a percent sign must be doubled. *)
	PROCEDURE EscapeBatch* (IN s: ARRAY OF CHAR; OUT t: ARRAY OF CHAR);
		VAR i, k: INTEGER;
	BEGIN
		i := 0; k := 0;
		WHILE (s[i] # 0X) & (k < LEN(t) - 2) DO
			t[k] := s[i]; INC(k); IF s[i] = "%" THEN t[k] := "%"; INC(k) END; INC(i)
		END;
		t[k] := 0X
	END EscapeBatch;

	PROCEDURE HasBadChar (IN s: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (s[i] >= " ") & (s[i] # '"') DO INC(i) END; RETURN s[i] # 0X
	END HasBadChar;

	PROCEDURE Start* (j: Job; OUT res: INTEGER);
		VAR a, b: RoboWin.Path; line, text, esc: RoboWin.Line; sys, p: RoboWin.Path; done: BOOLEAN; nl: ARRAY 3 OF CHAR;
	BEGIN
		Query(j);
		IF j.status = running THEN res := alreadyRunning; RETURN END;
		Quote(j.source, a); Quote(j.dest, b);
		IF (a = '""') OR (b = '""') THEN res := missingPath; RETURN END;
		IF HasBadChar(j.source) OR HasBadChar(j.dest) THEN res := badPath; RETURN END;
		Strings.ToLower(a, a); Strings.ToLower(b, b);
		IF a = b THEN res := samePath; RETURN END;
		p := j.dir + "\job.exit"; RoboWin.Delete(p);
		LogFile(j, p); RoboWin.Delete(p);
		RoboWin.SystemDir(sys); nl[0] := 0DX; nl[1] := 0AX; nl[2] := 0X;
		BuildCommand(j.source, j.dest, j.opt, line);
		RoboWin.Append(line, ' /UNILOG:"'); RoboWin.Append(line, p); RoboWin.Append(line, '"');
		EscapeBatch(line, esc);
		text := "@echo off"; RoboWin.Append(text, nl);
		RoboWin.Append(text, "chcp 65001 >nul"); RoboWin.Append(text, nl);	(* this file is UTF-8 *)
		RoboWin.Append(text, esc); RoboWin.Append(text, nl);
		p := j.dir + "\job.exit"; EscapeBatch(p, esc);
		RoboWin.Append(text, '>"'); RoboWin.Append(text, esc); RoboWin.Append(text, '" echo %ERRORLEVEL%'); RoboWin.Append(text, nl);
		p := j.dir + "\job.cmd"; RoboWin.WriteUtf8(p, text, done);
		IF ~done THEN res := cannotWrite; RETURN END;
		line := '"' + sys + '\cmd.exe" /c ""' + p + '""';
		RoboWin.Run(line, 0, j.pid, j.startTime, done);
		IF ~done THEN res := cannotLaunch; RETURN END;
		RoboWin.Now(j.started); j.finished := ""; j.exitCode := codeRunning; j.status := running;
		Save(j, done); res := ok
	END Start;

	PROCEDURE Stop* (j: Job);
		VAR p: RoboWin.Path; done: BOOLEAN;
	BEGIN
		Query(j);
		IF j.status = running THEN
			RoboWin.KillTree(j.pid, j.startTime);
			IF ~RoboWin.Alive(j.pid, j.startTime) THEN
				p := j.dir + "\job.exit"; RoboWin.WriteUtf8(p, "-1", done); Query(j)
			END
		END
	END Stop;


	(* job list *)

	PROCEDURE Insert (j: Job);
		VAR i: INTEGER; old: POINTER TO ARRAY OF Job;
	BEGIN
		IF count = LEN(jobs) THEN
			old := jobs; NEW(jobs, 2 * count); FOR i := 0 TO count - 1 DO jobs[i] := old[i] END
		END;
		jobs[count] := j; INC(count)
	END Insert;

	PROCEDURE Refresh*;	(* reload the list from disk *)
		VAR list: RoboWin.NameList; n, i: INTEGER; j: Job; p: RoboWin.Path;
	BEGIN
		NEW(jobs, 16); count := 0; RoboWin.ListDirs(root, list, n);
		FOR i := 0 TO n - 1 DO
			p := root + "\" + list[i] + "\job.ini";
			IF RoboWin.Exists(p) THEN
				NEW(j); j.id := list[i]; j.dir := root + "\" + list[i]; Load(j);
				j.status := running; Query(j); Insert(j)
			END
		END
	END Refresh;

	PROCEDURE New* (): Job;	(* appears on disk with the first Save *)
		VAR j: Job; i, k, n: INTEGER; t: ARRAY 32 OF CHAR; p: RoboWin.Path;
	BEGIN
		NEW(j); RoboWin.Now(t); i := 0; k := 0;
		WHILE t[i] # 0X DO
			IF (t[i] >= "0") & (t[i] <= "9") THEN j.id[k] := t[i]; INC(k) ELSIF t[i] = " " THEN j.id[k] := "-"; INC(k) END; INC(i)
		END;
		j.id[k] := 0X; n := 1; p := root + "\" + j.id;
		WHILE RoboWin.Exists(p) DO INC(n); p := root + "\" + j.id + "-"; RoboWin.AppendInt(p, n) END;
		IF n > 1 THEN RoboWin.Append(j.id, "-"); RoboWin.AppendInt(j.id, n) END;
		j.dir := p; SetDefaults(j.opt); j.name := "New job"; j.status := new; j.exitCode := codeRunning;
		RETURN j
	END New;

	PROCEDURE Store* (j: Job; OUT done: BOOLEAN);	(* save, and add to the list if it is new *)
		VAR i: INTEGER;
	BEGIN
		RoboWin.MakeDirs(j.dir); Save(j, done);
		IF done THEN
			i := 0; WHILE (i < count) & (jobs[i] # j) DO INC(i) END;
			IF i = count THEN Insert(j) END
		END
	END Store;

	PROCEDURE Remove* (j: Job; OUT done: BOOLEAN);	(* deletes only the files a job creates, never the copied data *)
		VAR i: INTEGER;
		PROCEDURE Del (name: ARRAY OF CHAR);
			VAR p: RoboWin.Path;
		BEGIN p := j.dir + "\" + name; RoboWin.Delete(p)
		END Del;
	BEGIN
		Query(j); done := j.status # running;
		IF done THEN
			Del("job.cmd"); Del("job.exit"); Del("robocopy.log"); Del("job.ini"); RoboWin.RemoveDir(j.dir);
			i := 0; WHILE (i < count) & (jobs[i] # j) DO INC(i) END;
			IF i < count THEN
				DEC(count); WHILE i < count DO jobs[i] := jobs[i + 1]; INC(i) END; jobs[count] := NIL
			END
		END
	END Remove;

	PROCEDURE SetRoot* (IN path: ARRAY OF CHAR);
	BEGIN
		root := path$; RoboWin.MakeDirs(root); Refresh
	END SetRoot;

	PROCEDURE UseDefaultRoot*;
		VAR p: RoboWin.Path;
	BEGIN
		RoboWin.GetEnv("LOCALAPPDATA", p); p := p + "\RoboCopyOberon\Jobs"; SetRoot(p)
	END UseDefaultRoot;

BEGIN
	NEW(jobs, 16); count := 0
END RoboJobs.
