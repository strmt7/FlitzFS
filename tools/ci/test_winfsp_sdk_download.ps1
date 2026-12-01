Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http

# Test the production download function without opening an MSI or making an
# external request. The rest of the staging script requires native Windows.
$tokens = $null
$errors = $null
$parsed = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'prepare_winfsp_sdk.ps1'), [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw 'WinFsp SDK staging script has parse errors.' }
$download = $parsed.Find({
    param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-WinfspAssetResponse'
}, $true)
if (-not $download) { throw 'WinFsp SDK asset response function is missing.' }
. ([scriptblock]::Create($download.Extent.Text))

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Net;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;

public sealed class SdkReplyBody : ByteArrayContent {
    public bool Released { get; private set; }
    public SdkReplyBody() : base(new byte[] { 1, 2, 3 }) {}
    protected override void Dispose(bool disposing) {
        if (disposing) Released = true;
        base.Dispose(disposing);
    }
}

public sealed class SdkResponseFixture : HttpMessageHandler {
    private readonly int[] statuses;
    public readonly List<Uri> Requests = new List<Uri>();
    public readonly List<SdkReplyBody> Bodies = new List<SdkReplyBody>();

    public SdkResponseFixture(int[] statuses) {
        this.statuses = statuses;
    }

    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellation) {
        cancellation.ThrowIfCancellationRequested();
        int next = Requests.Count;
        if (next >= statuses.Length || request.Method != HttpMethod.Get)
            throw new InvalidOperationException("Unexpected SDK request");
        if (next > 0 && !Bodies[next - 1].Released)
            throw new InvalidOperationException("SDK response still open on retry");
        Requests.Add(request.RequestUri);
        SdkReplyBody content = new SdkReplyBody();
        Bodies.Add(content);
        return Task.FromResult(new HttpResponseMessage((HttpStatusCode)statuses[next]) { Content = content });
    }
}
'@

function Test-AssetRoute([int[]]$Statuses, [int]$Expected) {
    $source = [uri]'https://example.invalid/releases/download/v2.2/winfsp.msi'
    $fixture = [SdkResponseFixture]::new($Statuses)
    $client = [Net.Http.HttpClient]::new($fixture)
    $response = $null
    try {
        $response = Get-WinfspAssetResponse $client $source ([Threading.CancellationToken]::None)
        if ([int]$response.StatusCode -ne $Expected -or $fixture.Requests.Count -ne $Statuses.Count -or
            $fixture.Requests[0] -ne $source) {
            throw 'Unexpected WinFsp asset status or request count.'
        }
        if ($Statuses.Count -eq 2) {
            $refresh = $fixture.Requests[1]
            if ($refresh.Scheme -cne $source.Scheme -or $refresh.Authority -cne $source.Authority -or
                $refresh.AbsolutePath -cne $source.AbsolutePath -or
                $refresh.Query -cnotmatch '^\?flitzfs-sdk-request=[0-9a-f]{32}$' -or
                -not $fixture.Bodies[0].Released) {
                throw 'Retry changed the asset or kept the failed response open.'
            }
        }
    } finally {
        if ($response) { $response.Dispose() }
        $client.Dispose()
    }
}

Test-AssetRoute @(200) 200
Test-AssetRoute @(500, 200) 200
Test-AssetRoute @(500, 500) 500
Test-AssetRoute @(500, 618) 618
Test-AssetRoute @(618, 200) 200
Test-AssetRoute @(618, 618) 618
Test-AssetRoute @(618, 500) 500
Test-AssetRoute @(404) 404
Test-AssetRoute @(429) 429
Write-Output 'PASS: nine WinFsp SDK download status and redirect cases'
