const fs = require('fs');
let content = fs.readFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/menu/MenuInit.cpp', 'utf-8');

content = content.replace(/device->/g, 'NervousSuperMother::getInstance()->');
content = content.replace(/menuActive/g, 'appState().menuActive');

fs.writeFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/menu/MenuInit.cpp', content);
console.log("Done");