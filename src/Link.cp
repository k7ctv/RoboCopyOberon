MODULE RoboLink;
(* Makes the stand-alone RoboCopyOberon.exe; started by build-exe.ps1, which writes build/link.txt and build/pack.txt. *)

	IMPORT SYSTEM, WinApi, Files, HostFiles, Stores, HostTextConv, TextViews, DevCommanders, DevLinker, DevPacker, StdLog;

	CONST exe = "RoboCopyOberon.exe"; rtManifest = 24; tries = 20;

	PROCEDURE SetPar (name: Files.Name);	(* the file becomes the parameter text of the next command *)
		VAR f: Files.File; s: Stores.Store;
	BEGIN
		f := Files.dir.Old(Files.dir.This("build"), name, Files.shared); ASSERT(f # NIL, 100);
		HostTextConv.ImportUtf8(f, s);
		NEW(DevCommanders.par); DevCommanders.par.text := s(TextViews.View).ThisModel();
		DevCommanders.par.beg := 0; DevCommanders.par.end := DevCommanders.par.text.Length()
	END SetPar;

	PROCEDURE AddManifest (OUT ok: BOOLEAN);	(* gives the buttons the current Windows look; must be done before packing *)
		VAR f: Files.File; r: Files.Reader; b: POINTER TO ARRAY OF BYTE; h: WinApi.HANDLE; res, n, err: INTEGER; p: HostFiles.FullName;
	BEGIN
		f := Files.dir.Old(Files.dir.This("tools"), "app.manifest", Files.shared); ASSERT(f # NIL, 100);
		NEW(b, f.Length()); r := f.NewReader(NIL); r.ReadBytes(b, 0, LEN(b)); f.Close;
		p := Files.dir.This("")(HostFiles.Locator).path + "\" + exe;
		n := 0;
		REPEAT	(* Windows can refuse the write while another program, such as a virus scanner, has the new file open *)
			h := WinApi.BeginUpdateResourceW(p, 0); res := 0;
			IF h # 0 THEN
				res := WinApi.UpdateResourceW(h, SYSTEM.VAL(WinApi.PtrWSTR, rtManifest), SYSTEM.VAL(WinApi.PtrWSTR, 1), 1033,
					SYSTEM.ADR(b[0]), LEN(b));
				IF res # 0 THEN res := WinApi.EndUpdateResourceW(h, 0) ELSE n := WinApi.EndUpdateResourceW(h, 1); n := tries END
			END;
			IF res = 0 THEN
				err := WinApi.GetLastError();	(* read it before anything else calls Windows *)
				StdLog.String("manifest not written, Windows error "); StdLog.Int(err); StdLog.Ln;
				INC(n); WinApi.Sleep(250)
			END
		UNTIL (res # 0) OR (n >= tries);
		ok := res # 0
	END AddManifest;

	PROCEDURE Make*;
		VAR ok: BOOLEAN;
	BEGIN
		SetPar("link.txt"); DevLinker.Link;
		AddManifest(ok);
		IF ok THEN SetPar("pack.txt"); DevPacker.PackThis ELSE StdLog.String("ERROR manifest could not be added"); StdLog.Ln END;
		DevCommanders.par := NIL
	END Make;

END RoboLink.
