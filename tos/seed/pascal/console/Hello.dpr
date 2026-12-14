program Hello;

uses
  SysUtils;

begin
  WriteLn('Hello from Pascal ', Format('%d', [SizeOf(Pointer) * 8]));
end.
