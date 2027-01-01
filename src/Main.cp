MODULE RoboMain;
(* User interface of RoboCopyOberon. The forms are Robo/Rsrc/Main and Robo/Rsrc/Edit. *)

	IMPORT Ports, Fonts, Dialog, Services, Views, Models, TextModels, TextViews, FormViews, FormModels, Containers,
		StdApi, StdCmds, StdTables, StdScrollers, RoboWin, RoboJobs;

	CONST
		cols = 7; logTail = 131072; period = 500; page = 15;	(* log lines kept in view *)	(* ms between polls *)

	TYPE
		Poll = POINTER TO RECORD (Services.Action) END;

	VAR
		table*: StdTables.Table;
		info*: RECORD
			command-: ARRAY 1024 OF CHAR;
			result-: ARRAY 256 OF CHAR;
			follow*: BOOLEAN
		END;
		edit*: RECORD
			name*, source*, dest*: RoboJobs.String;
			opt*: RoboJobs.Options
		END;

		cur, editing: RoboJobs.Job;
		log: TextModels.Model; logView: TextViews.View; logPane: Views.View;	(* text, its view, and the scroller around it *)
		logPos: LONGINT;
		line: ARRAY 1024 OF CHAR; lineLen: INTEGER; lastCh: CHAR;
		normal, red: TextModels.Attributes;
		poll: Poll;


	(* log pane *)

	PROCEDURE ClearLog;
	BEGIN
		IF log # NIL THEN
			Models.BeginModification(Models.notUndoable, log);
			log.Delete(0, log.Length());
			Models.EndModification(Models.notUndoable, log)
		END;
		logPos := -1; lineLen := 0; lastCh := 0X
	END ClearLog;

	PROCEDURE IsError (): BOOLEAN;
		VAR i, k: INTEGER; pat: ARRAY 8 OF CHAR;
	BEGIN
		pat := " ERROR "; i := 0;
		WHILE i + 7 <= lineLen DO
			k := 0; WHILE (k < 7) & (line[i + k] = pat[k]) DO INC(k) END;
			IF k = 7 THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END IsError;

	PROCEDURE FlushLine (w: TextModels.Writer; nl: BOOLEAN);
		VAR i: INTEGER;
	BEGIN
		IF IsError() THEN w.SetAttr(red) ELSE w.SetAttr(normal) END;
		FOR i := 0 TO lineLen - 1 DO w.WriteChar(line[i]) END;
		IF nl THEN w.WriteChar(0DX) END;
		lineLen := 0
	END FlushLine;

	PROCEDURE ShowEnd;	(* scroll so that the last page of the log is visible *)
		VAR r: TextModels.Reader; n: INTEGER;
	BEGIN
		r := log.NewReader(NIL); r.SetPos(log.Length()); n := 0;
		WHILE (r.Pos() > 0) & (n <= page) DO r.ReadPrev; IF r.char = 0DX THEN INC(n) END END;
		IF n > page THEN logView.SetOrigin(r.Pos() + 1, 0) ELSE logView.SetOrigin(0, 0) END
	END ShowEnd;

	PROCEDURE ReadPart (OUT more: BOOLEAN);	(* append up to 64 KB of what robocopy has written since the last call *)
		VAR b: ARRAY 65536 OF BYTE; p: RoboWin.Path; n, i: INTEGER; size: LONGINT; ok: BOOLEAN; w: TextModels.Writer; ch: CHAR;
	BEGIN
		more := FALSE;
		IF (cur = NIL) OR (log = NIL) THEN RETURN END;
		RoboJobs.LogFile(cur, p);
		IF logPos < 0 THEN	(* first read: show only the end of a long log *)
			RoboWin.ReadAt(p, 0, b, n, size, ok);
			IF ~ok OR (size < 2) THEN RETURN END;
			logPos := 2;	(* skip the byte order mark *)
			IF size > logTail THEN logPos := size - logTail; logPos := logPos - logPos MOD 2 END
		END;
		RoboWin.ReadAt(p, logPos, b, n, size, ok); n := n - n MOD 2;
		IF ok & (n > 0) THEN
			Models.BeginModification(Models.notUndoable, log);
			w := log.NewWriter(NIL); w.SetPos(log.Length()); i := 0;
			WHILE i < n DO
				ch := CHR(b[i] MOD 256 + 256 * (b[i + 1] MOD 256)); INC(i, 2);
				IF ch = 0AX THEN IF lastCh # 0DX THEN FlushLine(w, TRUE) END
				ELSIF ch = 0DX THEN FlushLine(w, TRUE)
				ELSIF (ch >= " ") OR (ch = 9X) THEN
					IF lineLen = LEN(line) THEN FlushLine(w, FALSE) END;
					line[lineLen] := ch; INC(lineLen)
				END;
				lastCh := ch
			END;
			INC(logPos, n); more := logPos + 1 < size;
			Models.EndModification(Models.notUndoable, log);
			IF info.follow THEN ShowEnd END;
			Views.Update(logPane, Views.keepFrames)	(* the scroll bar does not notice text changes by itself *)
		END
	END ReadPart;

	PROCEDURE ReadLog;	(* read to the end: after a job has finished there is no further poll *)
		VAR more: BOOLEAN; i: INTEGER;
	BEGIN
		i := 0; REPEAT ReadPart(more); INC(i) UNTIL ~more OR (i = 64) & (cur.status = RoboJobs.running)
	END ReadLog;


	(* job table and details *)

	PROCEDURE SetCell (row, col: INTEGER; IN s: ARRAY OF CHAR; VAR changed: BOOLEAN);
		VAR old, x: Dialog.String;
	BEGIN
		table.GetItem(row, col, old);
		IF old # s THEN x := s$; table.SetItem(row, col, x); changed := TRUE END
	END SetCell;

	PROCEDURE ShowRow (row: INTEGER; VAR changed: BOOLEAN);
		VAR j: RoboJobs.Job; s: Dialog.String; color: Ports.Color; c: BOOLEAN;
	BEGIN
		j := RoboJobs.jobs[row]; c := FALSE;
		SetCell(row, 0, j.name, c);
		RoboJobs.StatusText(j, s); SetCell(row, 1, s, c);
		s := ""; IF j.status IN {RoboJobs.success..RoboJobs.failed} THEN RoboWin.AppendInt(s, j.exitCode) END;
		SetCell(row, 2, s, c);
		SetCell(row, 3, j.started, c); SetCell(row, 4, j.finished, c);
		SetCell(row, 5, j.source, c); SetCell(row, 6, j.dest, c);
		IF c THEN
			CASE j.status OF
			| RoboJobs.running: color := Ports.blue
			| RoboJobs.success: color := Ports.RGBColor(0, 128, 0)
			| RoboJobs.notes: color := Ports.RGBColor(0, 110, 110)
			| RoboJobs.withErrors, RoboJobs.interrupted: color := Ports.RGBColor(190, 95, 0)
			| RoboJobs.failed: color := Ports.red
			| RoboJobs.cancelled: color := Ports.grey50
			ELSE color := Ports.black
			END;
			table.SetAttr(1, row, 1, row, {}, Fonts.bold, color); changed := TRUE
		END
	END ShowRow;

	PROCEDURE ShowDetails;
		VAR s: RoboWin.Line; n: INTEGER; c, f: LONGINT; found: BOOLEAN;
	BEGIN
		info.command := ""; info.result := "";
		IF cur # NIL THEN
			RoboJobs.BuildCommand(cur.source, cur.dest, cur.opt, s);
			IF LEN(s$) >= LEN(info.command) THEN s[LEN(info.command) - 1] := 0X END;
			info.command := s$;
			CASE cur.status OF
			| RoboJobs.new: info.result := "Not started yet."
			| RoboJobs.running: IF cur.opt.monitor THEN info.result := "Watching the source for changes." ELSE info.result := "Copying..." END
			| RoboJobs.interrupted: info.result := "The copy ended without reporting a result (for example after a reboot)."
			ELSE
				RoboJobs.Summary(cur, c, f, found);
				IF found THEN
					RoboWin.AppendInt(info.result, c); RoboWin.Append(info.result, " files copied, ");
					RoboWin.AppendInt(info.result, f); RoboWin.Append(info.result, " failed. ")
				END;
				RoboJobs.Explain(cur.exitCode, s); RoboWin.Append(info.result, s)
			END
		END;
		Dialog.Update(info)
	END ShowDetails;

	PROCEDURE Select (j: RoboJobs.Job);
		VAR i: INTEGER;
	BEGIN
		cur := j; ClearLog; ReadLog; ShowDetails;
		i := 0; WHILE (i < RoboJobs.count) & (RoboJobs.jobs[i] # j) DO INC(i) END;
		IF (j # NIL) & (i < RoboJobs.count) THEN table.Select(i, 0) ELSIF table.rows > 0 THEN table.Deselect END;
		Dialog.Update(table)
	END Select;

	PROCEDURE Rebuild;	(* fill the whole table *)
		VAR i: INTEGER; c: BOOLEAN;
	BEGIN
		table.SetSize(0, 0); table.SetSize(RoboJobs.count, cols);
		table.SetLabel(0, "Name"); table.SetLabel(1, "Status"); table.SetLabel(2, "Exit"); table.SetLabel(3, "Started");
		table.SetLabel(4, "Finished"); table.SetLabel(5, "Source"); table.SetLabel(6, "Destination");
		FOR i := 0 TO RoboJobs.count - 1 DO ShowRow(i, c) END;
		Dialog.Update(table)
	END Rebuild;

	PROCEDURE (a: Poll) Do;
		VAR i, old: INTEGER; changed, curChanged: BOOLEAN;
	BEGIN
		changed := FALSE; curChanged := FALSE;
		FOR i := 0 TO RoboJobs.count - 1 DO
			IF RoboJobs.jobs[i].status = RoboJobs.running THEN
				old := RoboJobs.jobs[i].status; RoboJobs.Query(RoboJobs.jobs[i]);
				IF RoboJobs.jobs[i].status # old THEN
					ShowRow(i, changed); IF RoboJobs.jobs[i] = cur THEN curChanged := TRUE END
				END
			END
		END;
		IF changed THEN Dialog.Update(table) END;
		IF (cur # NIL) & ((cur.status = RoboJobs.running) OR curChanged) THEN ReadLog END;
		IF curChanged THEN ShowDetails END;
		Services.DoLater(a, Services.Ticks() + period)
	END Do;

	PROCEDURE TableNotifier* (op, from, to: INTEGER);
	BEGIN
		IF (op = StdTables.select) & (from >= 0) & (from < RoboJobs.count) & (RoboJobs.jobs[from] # cur) THEN
			cur := RoboJobs.jobs[from]; ClearLog; ReadLog; ShowDetails
		END
	END TableNotifier;


	(* commands *)

	PROCEDURE SelectedGuard* (VAR par: Dialog.Par);
	BEGIN par.disabled := cur = NIL
	END SelectedGuard;

	PROCEDURE IdleGuard* (VAR par: Dialog.Par);	(* a job is selected and not running *)
	BEGIN par.disabled := (cur = NIL) OR (cur.status = RoboJobs.running)
	END IdleGuard;

	PROCEDURE RunningGuard* (VAR par: Dialog.Par);
	BEGIN par.disabled := (cur = NIL) OR (cur.status # RoboJobs.running)
	END RunningGuard;

	PROCEDURE Ask (q: ARRAY OF CHAR): BOOLEAN;
		VAR res: INTEGER;
	BEGIN
		Dialog.GetOK(q, "", "", "", {Dialog.yes, Dialog.no}, res); RETURN res = Dialog.yes
	END Ask;

	PROCEDURE OpenEditor (j: RoboJobs.Job; title: ARRAY OF CHAR);
		VAR v: Views.View;
	BEGIN
		editing := j; edit.name := j.name; edit.source := j.source; edit.dest := j.dest; edit.opt := j.opt;
		Dialog.Update(edit);
		StdApi.OpenToolDialog("Robo/Rsrc/Edit", title, v)
	END OpenEditor;

	PROCEDURE New*;
	BEGIN OpenEditor(RoboJobs.New(), "Job")
	END New;

	PROCEDURE Edit*;
	BEGIN
		IF (cur # NIL) & (cur.status # RoboJobs.running) THEN OpenEditor(cur, "Job") END
	END Edit;

	PROCEDURE Remove*;
		VAR ok: BOOLEAN;
	BEGIN
		IF (cur # NIL) & Ask("Remove this job from the list? Its log is deleted. Copied files are not touched.") THEN
			RoboJobs.Remove(cur, ok);
			IF ok THEN
				cur := NIL; Rebuild;
				IF RoboJobs.count > 0 THEN Select(RoboJobs.jobs[RoboJobs.count - 1]) ELSE Select(NIL) END
			ELSE Dialog.ShowMsg("Stop the job before removing it.")
			END
		END
	END Remove;

	PROCEDURE Start*;
		VAR res: INTEGER;
	BEGIN
		IF cur = NIL THEN RETURN END;
		IF (cur.opt.mode = RoboJobs.mirror)
			& ~Ask("MIRROR deletes everything in the destination that is not in the source. Start this job?") THEN RETURN END;
		IF (cur.opt.move # RoboJobs.copy)
			& ~Ask("MOVE deletes the source files after copying them. Start this job?") THEN RETURN END;
		ClearLog; RoboJobs.Start(cur, res);
		CASE res OF
		| RoboJobs.ok:
		| RoboJobs.missingPath: Dialog.ShowMsg("Source and destination are required.")
		| RoboJobs.samePath: Dialog.ShowMsg("Source and destination are the same folder.")
		| RoboJobs.badPath: Dialog.ShowMsg("Source or destination contains a character that is not allowed.")
		| RoboJobs.alreadyRunning: Dialog.ShowMsg("This job is already running.")
		| RoboJobs.cannotWrite: Dialog.ShowMsg("The job folder cannot be written.")
		| RoboJobs.cannotLaunch: Dialog.ShowMsg("Robocopy could not be started.")
		END;
		Rebuild; Select(cur)
	END Start;

	PROCEDURE Stop*;
	BEGIN
		IF cur # NIL THEN
			RoboJobs.Stop(cur);
			IF cur.status = RoboJobs.running THEN Dialog.ShowMsg("The job could not be stopped.") END;
			Rebuild; Select(cur)
		END
	END Stop;

	(* editor *)

	PROCEDURE MonitorGuard* (VAR par: Dialog.Par);
	BEGIN par.disabled := ~edit.opt.monitor
	END MonitorGuard;

	PROCEDURE BrowseSource*;
		VAR ok: BOOLEAN;
	BEGIN
		RoboWin.ChooseFolder("Source folder", edit.source, ok); IF ok THEN Dialog.Update(edit) END
	END BrowseSource;

	PROCEDURE BrowseDest*;
		VAR ok: BOOLEAN;
	BEGIN
		RoboWin.ChooseFolder("Destination folder", edit.dest, ok); IF ok THEN Dialog.Update(edit) END
	END BrowseDest;

	PROCEDURE SaveJob*;
		VAR ok: BOOLEAN; j: RoboJobs.Job;
		PROCEDURE In (x, min, max: INTEGER): BOOLEAN;
		BEGIN RETURN (x >= min) & (x <= max)
		END In;
	BEGIN
		j := editing;
		IF j = NIL THEN RETURN END;
		RoboWin.Trim(edit.name); RoboWin.Trim(edit.source); RoboWin.Trim(edit.dest);
		IF (edit.name = "") OR (edit.source = "") OR (edit.dest = "") THEN
			Dialog.ShowMsg("Name, source and destination are required.")
		ELSIF ~In(edit.opt.threads, 0, 128) OR ~In(edit.opt.retries, 0, 10000) OR ~In(edit.opt.wait, 0, 3600)
			OR ~In(edit.opt.monChanges, 0, 10000) OR ~In(edit.opt.monMinutes, 0, 10000) THEN
			Dialog.ShowMsg("Allowed values: threads 0-128, retries 0-10000, wait 0-3600 seconds, watch 0-10000.")
		ELSIF j.status = RoboJobs.running THEN Dialog.ShowMsg("Stop the job before changing it.")
		ELSE
			j.name := edit.name; j.source := edit.source; j.dest := edit.dest; j.opt := edit.opt;
			RoboJobs.Store(j, ok);
			IF ok THEN editing := NIL; StdCmds.CloseDialog; Rebuild; Select(j)
			ELSE Dialog.ShowMsg("The job could not be saved.")
			END
		END
	END SaveJob;


	(* start *)

	PROCEDURE FindLog (v: Views.View);	(* the text view inside the form shows the log *)
		VAR r: FormModels.Reader; w, p: Views.View;
	BEGIN
		WITH v: FormViews.View DO
			r := v.ThisModel().NewReader(NIL); r.Set(NIL); r.ReadView(p);
			WHILE p # NIL DO
				w := StdScrollers.WrappedView(p);
				IF w IS TextViews.View THEN logView := w(TextViews.View); log := logView.ThisModel(); logPane := p;
					IF logView.ThisController() # NIL THEN logView.ThisController().SetOpts({Containers.noCaret}) END	(* read only *)
				END;
				r.ReadView(p)
			END
		ELSE
		END
	END FindLog;

	PROCEDURE Open*;
		VAR v: Views.View;
	BEGIN
		StdApi.OpenToolDialog("Robo/Rsrc/Main", "RoboCopy Oberon", v);
		IF v # NIL THEN
			FindLog(v); RoboJobs.UseDefaultRoot; Rebuild;
			IF RoboJobs.count > 0 THEN Select(RoboJobs.jobs[RoboJobs.count - 1]) ELSE Select(NIL) END;
			IF poll = NIL THEN NEW(poll) END;
			Services.RemoveAction(poll); Services.DoLater(poll, Services.Ticks() + period)
		END
	END Open;

BEGIN
	info.follow := TRUE; logPos := -1;
	normal := TextModels.NewTypeface(TextModels.NewSize(TextModels.dir.attr, 8 * Fonts.point), "Consolas");
	red := TextModels.NewColor(normal, Ports.red);
	RoboJobs.SetDefaults(edit.opt)
END RoboMain.
