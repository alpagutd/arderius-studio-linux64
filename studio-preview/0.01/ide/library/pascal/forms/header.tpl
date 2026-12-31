{$mode objfpc}
{$apptype gui}
{$asmmode att}

program GeneratedForm;

type
  TRadWidget = record
    Kind: Integer;
    Id: DWord;
    X, Y, W, H: Integer;
    Name: ShortString;
    Caption: ShortString;
  end;

const
  FormTitle = @TITLE@;
  FormBg = @BG@;
  FormAccent = @ACCENT@;
  FormButton = @BUTTON@;
  FormText = @TEXT@;
  FormWidth = @WIDTH@;
  FormHeight = @HEIGHT@;

  Widgets: array[0..@COUNT@] of TRadWidget = (
