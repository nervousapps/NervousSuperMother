const fs = require('fs');
let content = fs.readFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/idle_render.h', 'utf-8');

content = content.replace(/device->/g, 'NervousSuperMother::getInstance()->');

fs.writeFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/idle_render.h', content);
console.log("Done");