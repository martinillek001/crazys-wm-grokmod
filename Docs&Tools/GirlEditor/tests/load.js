// Loads the scripts of the editor and the data of the built page into Node.
const fs = require('fs'), path = require('path');
const dir = path.join(__dirname, '..');
const page = fs.readFileSync(path.join(dir, 'GirlEditor.html'), 'utf8');
for (const f of ['core.js', 'generator_data.js', 'generator.js']) require(path.join(dir, 'src', f));
globalThis.GE.setData(JSON.parse(/<script type="application\/json" id="data">([\s\S]*?)<\/script>/.exec(page)[1]));
module.exports = {GE: globalThis.GE, root: path.join(dir, '..', '..')};
