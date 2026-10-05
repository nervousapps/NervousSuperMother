const fs = require('fs');
let content = fs.readFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/menu/MenuCallbacks.cpp', 'utf-8');

content = content.replace(/device->/g, 'NervousSuperMother::getInstance()->');
content = content.replace(/nmmEnc0Val/g, 'appState().enc0Val');
content = content.replace(/nmmEnc1Val/g, 'appState().enc1Val');
content = content.replace(/menuActive/g, 'appState().menuActive');
content = content.replace(/player_index/g, 'appState().playerIndex');
content = content.replace(/numDirectory/g, 'appState().numDirectory');
content = content.replace(/numFile/g, 'appState().numFile');
content = content.replace(/totalDirectories/g, 'banks().totalDirectories');
content = content.replace(/directoriesList/g, 'banks().directoriesList');
content = content.replace(/editableBank/g, 'banks().editableBank');
content = content.replace(/hasSD/g, 'banks().hasSD');
content = content.replace(/sampleplayerBaseDir/g, 'banks().sampleplayerBaseDir');
content = content.replace(/loadingClipIndex/g, 'appState().loadingClipIndex');

fs.writeFileSync('/Users/achillepenet/Documents/Arduino/NervousSuperMother/src/menu/MenuCallbacks.cpp', content);
console.log("Done");