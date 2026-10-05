const fs = require('fs');
let content = fs.readFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/main.cpp', 'utf-8');

content = content.replace(/device->/g, 'NervousSuperMother::getInstance()->');
content = content.replace(/nmmMasterVolume/g, 'settings.getMasterVolume()');

fs.writeFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/main.cpp', content);
console.log("Done");