var text = efx.io.loadText('resource_probe.txt');
if (!text || text.indexOf('probe-text') !== 0) {
    throw new Error('unexpected standalone script root');
}
efx.log('standalone-script-ok');
