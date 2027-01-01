MODULE RoboMake;
(* Command-line build helper. Start:  BlackBox.exe /USE <project> /LOAD RoboMake
	Reads src/make.lst, one entry per line:
		Name			compile src/Name.cp and store it as Robo/Mod/Name.odc
		!Mod.Proc	run a command
	/PAR x.lst before /LOAD selects another list.
	Writes build.log and ends BlackBox. RoboMake.Pull writes edited .odc sources back to src. *)

	IMPORT WinApi, Files, Stores, Views, Dialog, HostTextConv,
		TextModels, TextViews, StdLog, DevCompiler, DevMarkers;

	VAR failed: BOOLEAN;

	PROCEDURE ReadLine (r: Files.Reader; OUT s: ARRAY OF CHAR);
		VAR b: BYTE; i: INTEGER;
	BEGIN
		i := 0; r.ReadByte(b);
		WHILE ~r.eof & (b # 10) DO
			IF (b > 32) & (i < LEN(s) - 1) THEN s[i] := CHR(b); INC(i) END;
			r.ReadByte(b)
		END;
		s[i] := 0X
	END ReadLine;

	PROCEDURE ReportErrors (t: TextModels.Model; IN name: ARRAY OF CHAR);
		VAR r: TextModels.Reader; line, col: INTEGER;
	BEGIN
		r := t.NewReader(NIL); r.SetPos(0); line := 1; col := 1; r.Read;
		WHILE ~r.eot DO
			IF r.view # NIL THEN
				IF r.view IS DevMarkers.View THEN
					StdLog.String("ERROR "); StdLog.String(name); StdLog.Char(":"); StdLog.Int(line); StdLog.Char(":"); StdLog.Int(col);
					StdLog.String(" #"); StdLog.Int(r.view(DevMarkers.View).err); StdLog.Ln
				END
			ELSIF r.char = 0DX THEN INC(line); col := 1
			ELSE INC(col)
			END;
			r.Read
		END
	END ReportErrors;

	PROCEDURE Save (v: Views.View; IN path, file: ARRAY OF CHAR; text: BOOLEAN);
		VAR f: Files.File; loc: Files.Locator; res: INTEGER; n: Files.Name;
	BEGIN
		loc := Files.dir.This(path); n := file$;
		IF text THEN
			f := Files.dir.New(loc, Files.dontAsk); HostTextConv.ExportUtf8(v, f);
			f.Register(n, "", Files.dontAsk, res)
		ELSE
			Views.RegisterView(v, loc, n); res := loc.res
		END;
		IF res # 0 THEN StdLog.String("cannot write "); StdLog.String(file); StdLog.Ln; failed := TRUE END
	END Save;

	PROCEDURE Compile (IN name: ARRAY OF CHAR);
		VAR f: Files.File; s: Stores.Store; t: TextModels.Model; err: BOOLEAN; n: Files.Name;
	BEGIN
		n := name + ".cp";
		f := Files.dir.Old(Files.dir.This("src"), n, Files.shared);
		IF f = NIL THEN StdLog.String("ERROR missing "); StdLog.String(n); StdLog.Ln; failed := TRUE
		ELSE
			HostTextConv.ImportUtf8(f, s);
			Save(s(Views.View), "Robo/Mod", name, FALSE);
			t := s(TextViews.View).ThisModel();
			DevCompiler.CompileText(t, 0, err);
			IF err THEN failed := TRUE; ReportErrors(t, n) END
		END
	END Compile;

	PROCEDURE Finish;
		VAR t: TextModels.Model;
	BEGIN
		IF failed THEN StdLog.String("BUILD FAILED") ELSE StdLog.String("BUILD OK") END; StdLog.Ln;
		StdLog.text.Append(StdLog.buf);
		t := TextModels.CloneOf(StdLog.text); t.InsertCopy(0, StdLog.text, 0, StdLog.text.Length());
		Save(TextViews.dir.New(t), "", "build.log", TRUE);
		WinApi.ExitProcess(0)
	END Finish;

	PROCEDURE Pull*;
		VAR f: Files.File; r: Files.Reader; s: ARRAY 256 OF CHAR; v: Views.View; n: Files.Name;
	BEGIN
		f := Files.dir.Old(Files.dir.This("src"), "make.lst", Files.shared);
		r := f.NewReader(NIL);
		REPEAT
			ReadLine(r, s);
			IF (s # "") & (s[0] # "!") THEN
				n := s$; v := Views.OldView(Files.dir.This("Robo/Mod"), n);
				IF v # NIL THEN Save(v, "src", n + ".cp", TRUE); StdLog.String("pulled " + n); StdLog.Ln END
			END
		UNTIL r.eof
	END Pull;

	PROCEDURE Build*;
		VAR f: Files.File; r: Files.Reader; s: ARRAY 256 OF CHAR; res: INTEGER; cmd: ARRAY 256 OF CHAR; i: INTEGER;
		list: Files.Name;
	BEGIN
		list := "make.lst"; IF Dialog.commandLinePars # "" THEN list := Dialog.commandLinePars$ END;
		f := Files.dir.Old(Files.dir.This("src"), list, Files.shared);
		IF f # NIL THEN
			r := f.NewReader(NIL);
			REPEAT
				ReadLine(r, s);
				IF (s # "") & ~failed THEN
					IF s[0] = "!" THEN
						i := 0; REPEAT cmd[i] := s[i + 1]; INC(i) UNTIL s[i] = 0X;
						cmd[i] := 0X;
						StdLog.String("run " + cmd); StdLog.Ln;
						Dialog.Call(cmd, " ", res);
						IF res # 0 THEN failed := TRUE; StdLog.String("ERROR command failed "); StdLog.Int(res); StdLog.Ln END
					ELSE Compile(s)
					END
				END
			UNTIL r.eof
		ELSE failed := TRUE
		END;
		Finish
	END Build;

	PROCEDURE Auto;
		VAR p: WinApi.PtrWSTR; i, j: INTEGER; key: ARRAY 16 OF CHAR;
	BEGIN	(* build only when loaded with /LOAD RoboMake, not when used from the IDE *)
		p := WinApi.GetCommandLineW(); key := "/LOAD RoboMake"; i := 0;
		WHILE p[i] # 0X DO
			j := 0; WHILE (key[j] # 0X) & (p[i + j] = key[j]) DO INC(j) END;
			IF key[j] = 0X THEN Build; RETURN END;
			INC(i)
		END
	END Auto;

BEGIN
	failed := FALSE; Auto
END RoboMake.
