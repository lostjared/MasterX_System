program func_string_test;
var
    s, old: string;
    i: integer;

function make_label(value: integer): string;
var
    tmp: string;
begin
    tmp := 'label ' + inttostr(value);
    make_label := tmp;
end;

function wrap_label(value: integer): string;
begin
    if value = 0 then
        exit('static label');
    wrap_label := make_label(value);
end;

function same_label(text: string): string;
begin
    same_label := text;
end;

procedure print_banner(text: string);
begin
    writeln(text);
end;

begin
    for i := 1 to 3 do
    begin
        old := wrap_label(i);
        s := wrap_label(i + 10);
        s := same_label(s);
        print_banner(old);
        print_banner(s);
    end;
    s := wrap_label(0);
    print_banner(s);
end.
