{$mode objfpc}{$H+}
program GeneratedForm;
type
  TRadCallback = procedure(Sender, EventType, Value: LongInt); cdecl;
  TRadWidget = record
    Kind: Integer; Id: DWord;
    X, Y, W, H: Integer;
    Name, Caption: ShortString;
  end;
function ard_rad_open(Title: PChar; W,H: LongInt; Bg,Accent,Button,Ink: DWord): LongInt; cdecl; external 'ardrad';
function ard_rad_add(Kind: LongInt; Id: DWord; X,Y,W,H: LongInt; Caption: PChar): LongInt; cdecl; external 'ardrad';
function ard_rad_text(Id: DWord): PChar; cdecl; external 'ardrad';
function ard_rad_set_text(Id: DWord; Value: PChar): LongInt; cdecl; external 'ardrad';
function ard_rad_choice(Id: DWord): LongInt; cdecl; external 'ardrad';
function ard_rad_set_choice(Id: DWord; Value: LongInt): LongInt; cdecl; external 'ardrad';
function ard_rad_checked(Id: DWord): LongInt; cdecl; external 'ardrad';
function ard_rad_set_checked(Id: DWord; Value: LongInt): LongInt; cdecl; external 'ardrad';
function ard_rad_loop(Callback: TRadCallback): LongInt; cdecl; external 'ardrad';
procedure ard_rad_close; cdecl; external 'ardrad';
const
  FormTitle = @TITLE@;
  Widgets: array[0..@COUNT@] of TRadWidget = (
