MODULE RoboLink;
(* Makes the stand-alone RoboCopyOberon.exe; started by build-exe.ps1, which writes build/link.txt and build/pack.txt. *)

	IMPORT SYSTEM, WinApi, Files, HostFiles, Stores, HostTextConv, TextViews, DevCommanders, DevLinker, DevPacker, StdLog;

	CONST exe = "RoboCopyOberon.exe"; rtManifest = 24;

	PROCEDURE SetPar (name: Files.Name);	(* the file becomes the parameter text of the next command *)
		VAR f: Files.File; s: Stores.Store;
	BEGIN
		f := Files.dir.Old(Files.dir.This("build"), name, Files.shared); ASSERT(f # NIL, 100);
		HostTextConv.ImportUtf8(f, s);
		NEW(DevCommanders.par); DevCommanders.par.text := s(TextViews.View).ThisModel();
		DevCommanders.par.beg := 0; DevCommanders.par.end := DevCommanders.par.text.Length()
	END SetPar;

	PROCEDURE AddManifest;	(* gives the buttons the current Windows look; must be done before packing *)
		VAR f: Files.File; r: Files.Reader; b: POINTER TO ARRAY OF BYTE; h: WinApi.HANDLE; res: INTEGER; p: HostFiles.FullName;
	BEGIN
		f := Files.dir.Old(Files.dir.This("tools"), "app.manifest", Files.shared); ASSERT(f # NIL, 100);
		NEW(b, f.Length()); r := f.NewReader(NIL); r.ReadBytes(b, 0, LEN(b)); f.Close;
		p := Files.dir.This("")(HostFiles.Locator).path + "\" + exe;
		h := WinApi.BeginUpdateResourceW(p, 0); ASSERT(h # 0, 101);
		res := WinApi.UpdateResourceW(h, SYSTEM.VAL(WinApi.PtrWSTR, rtManifest), SYSTEM.VAL(WinApi.PtrWSTR, 1), 1033,
			SYSTEM.ADR(b[0]), LEN(b)); ASSERT(res # 0, 102);
		res := WinApi.EndUpdateResourceW(h, 0); ASSERT(res # 0, 103)
	END AddManifest;

	PROCEDURE Make*;
	BEGIN
		SetPar("link.txt"); DevLinker.Link;
		AddManifest;
		SetPar("pack.txt"); DevPacker.PackThis;
		DevCommanders.par := NIL
	END Make;

END RoboLink.
