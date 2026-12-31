(Kind: -1; Id: 0; X: 0; Y: 0; W: 0; H: 0;
     Name: ''; Caption: '')
  );

  EvCreate = 0; EvClose = 1; EvClick = 2;
  EvKeyDown = 4; EvFocus = 6; EvBlur = 7;

var
  I: Integer;
  E: DWord;
  Skin: DWord;
  Mouse: TKosPoint;
  Done: Boolean;
  FocusId, HitId, KeyValue: DWord;

function RadSkinHeight: DWord; assembler;
asm
  pushl %ebx
  movl $48, %eax
  movl $4, %ebx
  int $0x40
  popl %ebx
end;

procedure Bar(X, Y, W, H: Integer; Color: DWord);
begin
  if (W > 0) and (H > 0) then
    kos_drawrect(X, Y, W - 1, H - 1, Color);
end;

procedure PaintWidget(const C: TRadWidget);
var
  X, Y: Integer;
begin
  X := C.X + 1;
  Y := C.Y + Skin;

  if C.Kind = 1 then
  begin
    kos_drawtext(X, Y + 3, C.Caption, $10000000 or FormText);
    Exit;
  end;

  if (C.Kind = 3) or (C.Kind = 4) then
  begin
    Bar(X, Y + 4, 14, 14, $777777);
    Bar(X + 1, Y + 5, 12, 12, $FFFFFF);

    kos_drawtext(
      X + 19, Y + 3, C.Caption, $10000000 or FormText
    );

    Exit;
  end;

  Bar(X, Y, C.W, C.H, FormAccent);

  if (C.Kind = 0) or (C.Kind = 7) then
    Bar(X + 1, Y + 1, C.W - 2, C.H - 2, FormButton)
  else
    Bar(X + 1, Y + 1, C.W - 2, C.H - 2, FormBg);

  kos_drawtext(
    X + 4,
    Y + 3,
    C.Caption,
    $10000000 or FormText
  );
end;

procedure PaintForm;
var
  N: Integer;
begin
  kos_begindraw();

  kos_definewindow(
    30, 30,
    FormWidth + 2,
    FormHeight + Skin + 1,
    $13000000 or FormBg
  );

  kos_setcaption(FormTitle);

  for N := Low(Widgets) to High(Widgets) do
    if Widgets[N].Kind >= 0 then
      PaintWidget(Widgets[N]);

  kos_enddraw();
end;

@EVENT_HANDLERS@
procedure RadDispatch(Sender, EventType, Value: LongInt);
begin
@EVENT_DISPATCH@end;

function RadMouseEvent: DWord; assembler;
asm
  pushl %ebx
  movl $37, %eax
  movl $3, %ebx
  int $0x40
  popl %ebx
end;

function RadKey: DWord; assembler;
asm
  movl $2, %eax
  int $0x40
end;

begin
  Skin := RadSkinHeight;
  if (Skin = 0) or (Skin >= 128) then
    Skin := 24;

  Done := False;
  FocusId := 0;
  kos_setkeyboardmode(0);
  kos_maskevents(DWord($C0000027));

  PaintForm;
  RadDispatch(0, EvCreate, 0);

  repeat
    E := kos_getevent();
    case E of
      SE_PAINT: PaintForm;
      SE_KEYBOARD:
        begin
          KeyValue := RadKey;
          if (KeyValue and $FF) = 0 then
            RadDispatch(FocusId, EvKeyDown, (KeyValue shr 8) and $FFFF);
        end;

      SE_BUTTON:
        if (kos_getbutton() shr 8) = BTN_CLOSE then
        begin
          if FocusId <> 0 then RadDispatch(FocusId, EvBlur, 0);
          RadDispatch(0, EvClose, 0);
          Done := True;
        end;

      SE_MOUSE:
        if (RadMouseEvent and $100) <> 0 then
        begin
          Mouse := kos_getmousewinpos();
          if (Mouse.X >= 1) and (Mouse.X < FormWidth + 1) and
             (Mouse.Y >= Skin) and (Mouse.Y < FormHeight + Skin) then
          begin
            HitId := 0;
            for I := High(Widgets) downto Low(Widgets) do
              if (Widgets[I].Kind >= 0) and
                 (Mouse.X >= Widgets[I].X + 1) and
                 (Mouse.X < Widgets[I].X + Widgets[I].W + 1) and
                 (Mouse.Y >= Widgets[I].Y + Skin) and
                 (Mouse.Y < Widgets[I].Y + Skin + Widgets[I].H) then
              begin
                HitId := Widgets[I].Id;
                Break;
              end;
            if HitId <> FocusId then
            begin
              if FocusId <> 0 then RadDispatch(FocusId, EvBlur, 0);
              FocusId := HitId;
              if FocusId <> 0 then RadDispatch(FocusId, EvFocus, 0);
            end;
            RadDispatch(HitId, EvClick, 0);
          end;
        end;
    end;
  until Done;
end.
