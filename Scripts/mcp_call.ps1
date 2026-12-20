# Send one UnrealMCP command to the Editor running on this machine.
# MCP binds 127.0.0.1:55557 only; reach it via SSH as nightmare-agent,
# never by opening the port. Usage:
#   .\Scripts\mcp_call.ps1 -Type get_actors_in_level
#   .\Scripts\mcp_call.ps1 -Type take_screenshot -ParamsJson '{"filepath":"D:/DDD/agent/nightmare/Saved/LoopEngineering/shot.png"}'
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Type,
    [string]$ParamsJson = '{}',
    [int]$Port = 55557
)
$ErrorActionPreference = 'Stop'
$Payload = '{"type":"' + $Type + '","params":' + $ParamsJson + '}'
$Client = New-Object Net.Sockets.TcpClient
$Client.Connect('127.0.0.1', $Port)
$Stream = $Client.GetStream()
$Bytes = [Text.Encoding]::UTF8.GetBytes($Payload)
$Stream.Write($Bytes, 0, $Bytes.Length)
$Stream.ReadTimeout = 30000
$Buffer = New-Object byte[] 1048576
$Total = 0
try {
    while (($Read = $Stream.Read($Buffer, $Total, $Buffer.Length - $Total)) -gt 0) {
        $Total += $Read
        if ($Total -ge $Buffer.Length) { break }
    }
} catch [IO.IOException] {
    # Server closes after one reply; a reset after data is fine.
    if ($Total -eq 0) { throw }
}
$Client.Close()
[Text.Encoding]::UTF8.GetString($Buffer, 0, $Total)
