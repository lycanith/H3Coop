@echo off
rem Makes H3Linked-Presence.exe with the C# compiler Windows brings.
cd /d "%~dp0"
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /platform:anycpu /target:winexe /codepage:65001 /warn:4 /out:H3Linked-Presence.exe presence.cs after.cs
