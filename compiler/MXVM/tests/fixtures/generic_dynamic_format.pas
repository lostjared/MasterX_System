program GenericDynamicFormat;

procedure CheckFormat;
var
  text, trimFormat: string;
begin
  text := 'ABCD';
  trimFormat := format_text('%%.%llds', length(text) - 1);
  text := format_text(trimFormat, text);
  writeln(text);
end;

begin
  CheckFormat;
end.
