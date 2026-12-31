(Kind: -1; Id: 0; X: 0; Y: 0; W: 0; H: 0; Name: ''; Caption: '')
  );
@EVENT_HANDLERS@
procedure RadDispatch(Sender, EventType, Value: LongInt); cdecl;
begin
@EVENT_DISPATCH@end;
var I: Integer;
begin
  if ard_rad_open(PChar(AnsiString(FormTitle)),@WIDTH@,@HEIGHT@,@BG@,@ACCENT@,@BUTTON@,@TEXT@)=0 then Halt(1);
  for I:=Low(Widgets) to High(Widgets) do
    if Widgets[I].Kind>=0 then
      if ard_rad_add(Widgets[I].Kind,Widgets[I].Id,Widgets[I].X,Widgets[I].Y,Widgets[I].W,Widgets[I].H,PChar(AnsiString(Widgets[I].Caption)))=0 then Halt(1);
  if ard_rad_loop(@@RadDispatch)=0 then Halt(1);
end.
