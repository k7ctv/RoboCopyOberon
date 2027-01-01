MODULE RoboForms;
(* Generates Robo/Rsrc/Main.odc and Robo/Rsrc/Edit.odc. They are ordinary forms: once generated they can be
	changed in the form designer; then remove "!RoboForms.Make" from src/make.lst so they are not overwritten. *)

	IMPORT SYSTEM, Ports, Files, Views, Controls, Containers, Properties, Documents, FormModels, FormViews, TextModels, TextViews,
		StdTables, StdScrollers, StdLog;

	CONST pt = Ports.point; defColW = 30 * Ports.mm;

	VAR form: FormModels.Model; w: FormModels.Writer;

	PROCEDURE Put (v: Views.View; x, y, wd, h: INTEGER);
	BEGIN
		w.WriteView(v, x * pt, y * pt, (x + wd) * pt, (y + h) * pt)
	END Put;

	PROCEDURE P (link, label, guard, notifier: ARRAY OF CHAR): Controls.Prop;
		VAR p: Controls.Prop; i: INTEGER;
	BEGIN
		NEW(p); p.link := link$; p.label := label$; p.guard := guard$; p.notifier := notifier$; p.level := 0;
		FOR i := 0 TO 4 DO p.opt[i] := FALSE END;
		RETURN p
	END P;

	PROCEDURE Button (link, label, guard: ARRAY OF CHAR; kind, x, y, wd: INTEGER);	(* kind: 0 plain, 1 default, 2 cancel *)
		VAR p: Controls.Prop;
	BEGIN
		p := P(link, label, guard, ""); p.opt[Controls.default] := kind = 1; p.opt[Controls.cancel] := kind = 2;
		Put(Controls.dir.NewPushButton(p), x, y, wd, 19)
	END Button;

	PROCEDURE Label (label: ARRAY OF CHAR; x, y, wd: INTEGER);
		VAR p: Controls.Prop;
	BEGIN
		p := P("", label, "", ""); p.opt[Controls.left] := TRUE; Put(Controls.dir.NewCaption(p), x, y + 2, wd, 12)
	END Label;

	PROCEDURE Field (link, guard: ARRAY OF CHAR; x, y, wd: INTEGER);
		VAR p: Controls.Prop;
	BEGIN
		p := P(link, "", guard, ""); p.opt[Controls.left] := TRUE; Put(Controls.dir.NewField(p), x, y, wd, 16)
	END Field;

	PROCEDURE Check (link, label: ARRAY OF CHAR; x, y, wd: INTEGER);
	BEGIN
		Put(Controls.dir.NewCheckBox(P(link, label, "", "")), x, y, wd, 13)
	END Check;

	PROCEDURE Radio (link, label: ARRAY OF CHAR; level, x, y, wd: INTEGER);
		VAR p: Controls.Prop;
	BEGIN
		p := P(link, label, "", ""); p.level := level; Put(Controls.dir.NewRadioButton(p), x, y, wd, 13)
	END Radio;

	PROCEDURE Group (label: ARRAY OF CHAR; x, y, wd, h: INTEGER);
	BEGIN
		Put(Controls.dir.NewGroup(P("", label, "", "")), x, y, wd, h)
	END Group;

	(* StdTables lets only the mouse change column widths, so the generator sets its private arrays:
		columns: INTEGER; width, mode: ARRAY 256 OF INTEGER. They are then saved with the form. *)
	PROCEDURE SetColumns (v: Views.View; IN mm: ARRAY OF INTEGER);
		VAR a, end, i, x, ok: INTEGER;
	BEGIN
		a := SYSTEM.VAL(INTEGER, v); end := a + 4096; ok := 0;
		WHILE (ok < 64) & (a < end) DO
			SYSTEM.GET(a, x); IF x = defColW THEN INC(ok) ELSE ok := 0 END; INC(a, 4)
		END;
		ASSERT(ok = 64, 100); a := a - 64 * 4;
		SYSTEM.PUT(a - 4, LEN(mm));
		FOR i := 0 TO LEN(mm) - 1 DO
			SYSTEM.PUT(a + 4 * i, mm[i] * Ports.mm); SYSTEM.PUT(a + 1024 + 4 * i, -1)	(* left aligned *)
		END
	END SetColumns;

	PROCEDURE Begin (OUT v: FormViews.View; wd, h: INTEGER);
		VAR d: Documents.Document;
	BEGIN
		form := FormModels.dir.New(); v := FormViews.dir.New(form); w := form.NewWriter(NIL); w.Set(NIL);
		IF v.ThisController() # NIL THEN v.ThisController().SetOpts(Containers.layout) END;
		d := Documents.dir.New(v, wd * pt, h * pt)	(* fixes the window size *)
	END Begin;

	PROCEDURE Save (v: Views.View; name: Files.Name);
		VAR loc: Files.Locator;
	BEGIN
		loc := Files.dir.This("Robo/Rsrc"); Views.RegisterView(v, loc, name);
		IF loc.res # 0 THEN StdLog.String("ERROR cannot save form " + name); StdLog.Ln; HALT(100) END
	END Save;

	PROCEDURE MakeMain;
		VAR v: FormViews.View; t, text: Views.View; p: Controls.Prop; c: Containers.Controller; mm: ARRAY 7 OF INTEGER;
			tp: StdTables.Prop; sp: StdScrollers.Prop; r: FormModels.Reader; msg: Properties.SetMsg;
	BEGIN
		Begin(v, 700, 450);
		t := StdTables.dir.NewControl(P("RoboMain.table", "", "", "RoboMain.TableNotifier"));
		NEW(tp); tp.valid := {StdTables.layoutEditable, StdTables.dataEditable, StdTables.selectionStyle}; tp.known := tp.valid;
		tp.layoutEditable := TRUE; tp.dataEditable := FALSE; tp.selectionStyle := StdTables.rowSelect;
		msg.prop := tp; msg.old := NIL; Views.HandlePropMsg(t, msg);
		mm[0] := 40; mm[1] := 38; mm[2] := 10; mm[3] := 34; mm[4] := 34; mm[5] := 42; mm[6] := 42; SetColumns(t, mm);
		Put(t, 8, 8, 684, 140);
		Button("RoboMain.New", "&New...", "", 0, 8, 154, 62);
		Button("RoboMain.Edit", "&Edit...", "RoboMain.IdleGuard", 0, 74, 154, 62);
		Button("RoboMain.Remove", "&Remove", "RoboMain.IdleGuard", 0, 140, 154, 62);
		Button("RoboMain.Start", "&Start", "RoboMain.IdleGuard", 0, 222, 154, 62);
		Button("RoboMain.Stop", "S&top", "RoboMain.RunningGuard", 0, 288, 154, 62);
		Check("RoboMain.info.follow", "&Follow log", 612, 157, 80);
		Label("Command:", 8, 180, 50); Field("RoboMain.info.command", "", 60, 180, 632);
		Label("Result:", 8, 200, 50); Field("RoboMain.info.result", "", 60, 200, 632);
		text := TextViews.dir.New(TextModels.dir.New()); Put(text, 8, 222, 684, 220);
		c := v.ThisController(); Views.OpenAux(v, "RoboForms"); c.SetSingleton(text); StdScrollers.AddScroller; c.SetSingleton(NIL);
		NEW(sp); sp.valid := {StdScrollers.horBar, StdScrollers.verBar, StdScrollers.verHide, StdScrollers.width, StdScrollers.height};
		sp.known := sp.valid; sp.horBar := FALSE; sp.verBar := TRUE; sp.verHide := FALSE; sp.width := 0; sp.height := 0;
		r := form.NewReader(NIL); r.Set(NIL); r.ReadView(t); msg.prop := sp; msg.old := NIL;
		WHILE t # NIL DO
			IF StdScrollers.WrappedView(t) # t THEN Views.HandlePropMsg(t, msg) END; r.ReadView(t)
		END;
		Save(v, "Main")
	END MakeMain;

	PROCEDURE MakeEdit;
		VAR v: FormViews.View;
	BEGIN
		Begin(v, 468, 392);
		Label("Name:", 8, 8, 60); Field("RoboMain.edit.name", "", 72, 8, 388);
		Label("Source:", 8, 28, 60); Field("RoboMain.edit.source", "", 72, 28, 320); Button("RoboMain.BrowseSource", "Browse...", "", 0, 398, 26, 62);
		Label("Destination:", 8, 48, 60); Field("RoboMain.edit.dest", "", 72, 48, 320); Button("RoboMain.BrowseDest", "Browse...", "", 0, 398, 46, 62);
		Radio("RoboMain.edit.opt.mode", "Top folder only", 0, 18, 88, 200);
		Radio("RoboMain.edit.opt.mode", "Subfolders, skip empty (/S)", 1, 18, 103, 200);
		Radio("RoboMain.edit.opt.mode", "All subfolders (/E)", 2, 18, 118, 200);
		Radio("RoboMain.edit.opt.mode", "Mirror, deletes extras (/MIR)", 3, 18, 133, 200);
		Group("Subfolders", 8, 74, 220, 78);
		Radio("RoboMain.edit.opt.move", "Copy", 0, 250, 88, 200);
		Radio("RoboMain.edit.opt.move", "Move files (/MOV)", 1, 250, 103, 200);
		Radio("RoboMain.edit.opt.move", "Move files and folders (/MOVE)", 2, 250, 118, 200);
		Group("Copy or move", 240, 74, 220, 78);
		Check("RoboMain.edit.opt.restartable", "Restartable mode (/Z)", 18, 172, 200);
		Check("RoboMain.edit.opt.backup", "Backup mode (/B)", 18, 187, 200);
		Check("RoboMain.edit.opt.copyAll", "Copy all file info (/COPYALL)", 18, 202, 200);
		Check("RoboMain.edit.opt.excludeOlder", "Exclude older files (/XO)", 18, 217, 200);
		Check("RoboMain.edit.opt.excludeJunctions", "Exclude junctions (/XJ)", 250, 172, 200);
		Check("RoboMain.edit.opt.bytes", "Sizes in bytes (/BYTES)", 250, 187, 200);
		Check("RoboMain.edit.opt.noProgress", "No percentage in log (/NP)", 250, 202, 200);
		Group("Options", 8, 158, 452, 78);
		Label("Threads (/MT):", 8, 244, 70); Field("RoboMain.edit.opt.threads", "", 82, 244, 40);
		Label("Retries (/R):", 140, 244, 60); Field("RoboMain.edit.opt.retries", "", 204, 244, 40);
		Label("Wait, seconds (/W):", 262, 244, 90); Field("RoboMain.edit.opt.wait", "", 356, 244, 40);
		Check("RoboMain.edit.opt.monitor", "Keep watching the source", 8, 266, 128);
		Label("changes (/MON):", 140, 264, 74); Field("RoboMain.edit.opt.monChanges", "RoboMain.MonitorGuard", 216, 264, 40);
		Label("minutes (/MOT):", 276, 264, 76); Field("RoboMain.edit.opt.monMinutes", "RoboMain.MonitorGuard", 356, 264, 40);
		Label("Skip folders:", 8, 286, 70); Field("RoboMain.edit.opt.excludeDirs", "", 82, 286, 378);
		Label("Skip files:", 8, 306, 70); Field("RoboMain.edit.opt.excludeFiles", "", 82, 306, 378);
		Label("Separate several entries with |", 82, 323, 250);
		Label("More switches:", 8, 340, 70); Field("RoboMain.edit.opt.extra", "", 82, 340, 378);
		Button("RoboMain.SaveJob", "Save", "", 1, 328, 364, 62);
		Button("StdCmds.CloseDialog", "Cancel", "", 2, 398, 364, 62);
		Save(v, "Edit")
	END MakeEdit;

	PROCEDURE MakeMenus;	(* menu file of the stand-alone exe: it has no menu bar, this only defines the shortcut keys *)
		VAR t: TextModels.Model; tw: TextModels.Writer;
		PROCEDURE L (IN s: ARRAY OF CHAR);
			VAR i: INTEGER;
		BEGIN	(* ' stands for a double quote *)
			FOR i := 0 TO LEN(s$) - 1 DO IF s[i] = "'" THEN tw.WriteChar('"') ELSE tw.WriteChar(s[i]) END END; tw.WriteChar(0DX)
		END L;
	BEGIN
		t := TextModels.dir.New(); tw := t.NewWriter(NIL);
		L("MENU 'Edit'");
		L("'Cut' 'X' 'HostCmds.Cut' 'HostCmds.CutGuard'");
		L("'Copy' 'C' 'HostCmds.Copy' 'HostCmds.CopyGuard'");
		L("'Paste' 'V' 'HostCmds.Paste' 'HostCmds.PasteGuard'");
		L("'Select All' 'A' 'StdCmds.SelectAll' 'StdCmds.SelectAllGuard'");
		L("END");
		Save(TextViews.dir.New(t), "AppMenus")
	END MakeMenus;

	PROCEDURE Make*;
	BEGIN
		MakeMenus; MakeEdit; MakeMain
	END Make;

END RoboForms.
