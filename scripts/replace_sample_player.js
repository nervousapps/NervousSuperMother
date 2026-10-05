const fs = require('fs');
let content = fs.readFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/SamplePlayer.h', 'utf-8');

content = content.replace(/device->/g, 'NervousSuperMother::getInstance()->');
content = content.replace(/directoriesList/g, 'banks().directoriesList');
content = content.replace(/numDirectory/g, 'appState().numDirectory');
content = content.replace(/numFile/g, 'appState().numFile');
content = content.replace(/totalDirectories/g, 'banks().totalDirectories');
content = content.replace(/player_index/g, 'appState().playerIndex');

fs.writeFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/SamplePlayer.h', content);
console.log("Done");