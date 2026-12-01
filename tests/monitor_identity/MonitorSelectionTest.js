// Exercise the actual system-grabber option builder without a browser/Qt runtime.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../../www/js/grabber.js'), 'utf8');
const start = source.indexOf('window.schema.systemGrabber.properties.device.enum = ["auto"];');
const end = source.indexOf("$('#conf_cont').append", start);
assert(start >= 0 && end > start, 'Locate production system device option builder');
const builder = source.slice(start, end);

function options(saved, modes, names) {
    const device = {};
    vm.runInNewContext(builder, {
        window: {
            schema: { systemGrabber: { properties: { device } } },
            serverConfig: { systemGrabber: { device: saved } },
            serverInfo: { systemGrabbers: { modes, mode_names: names } }
        }
    });
    assert.equal(device.enum.length, device.options.enum_titles.length);
    // Model JSONEditor's coercion: unknown values become the first option.
    const editorValue = device.enum.includes(saved) ? saved : device.enum[0];
    assert.equal(editorValue, saved, 'Opening/saving the form must preserve the selection');
    return device;
}

const monitorA = 'MONITOR:opaque-A';
const monitorB = 'MONITOR:opaque-B';
let result = options(monitorA, [monitorB, monitorA], {
    [monitorA]: 'Screen A | \\\\.\\DISPLAY2',
    [monitorB]: 'Screen B | \\\\.\\DISPLAY1'
});
assert.equal(result.enum[2], monitorA);
assert.equal(result.options.enum_titles[2], 'Screen A | \\\\.\\DISPLAY2');
assert.equal(result.enum.filter(value => value === monitorA).length, 1);

result = options(monitorA, [monitorB], { [monitorB]: 'Other screen' });
assert.equal(result.enum[2], monitorA, 'Disconnected monitor remains selected');

const legacy = '\\\\.\\DISPLAY1|GPU';
result = options(legacy, [monitorA, monitorB], {});
assert.equal(result.enum[3], legacy, 'Legacy selection must not silently become auto');

result = options('auto', [monitorA, monitorB]);
assert.equal(result.enum.length, 3, 'Auto is not duplicated');
assert.equal(result.options.enum_titles[1], monitorA, 'Old server without labels falls back to IDs');

const multi = 'MULTI-MONITOR|GPU';
result = options(multi, [monitorA, multi], {});
assert.equal(result.enum.length, 3);
options(monitorA, [], {});
console.log('All monitor selection UI regression checks passed.');
