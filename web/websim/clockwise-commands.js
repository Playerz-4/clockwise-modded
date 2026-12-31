// Right-click menu actions as terminal commands. IDs match the Clockwise menu.
function g(group, prefix, rows) {
  return rows.map(([slug, id, label]) => ({ group, cmd: prefix ? prefix + ' ' + slug : slug, id, label }));
}
window.CW_COMMANDS = [
  ...g('pet', '', [
    ['say', 100, 'Say something'], ['wave', 101, 'Wave'], ['sit', 102, 'Sit down'],
    ['follow', 103, 'Follow my cursor'], ['teen-head', 104, 'Switch to teen head'],
    ['jump', 110, 'Jump onto something'], ['hang', 111, 'Hang from something'],
    ['ledge', 112, 'Sit on a ledge'], ['bye', 108, 'Bye Clockwise'], ['exit', 109, 'Bye everyone']
  ]),
  ...g('size', 'size', [['tiny', 105, 'Size: Tiny'], ['medium', 106, 'Size: Medium'], ['big', 107, 'Size: Big']]),
  ...g('accessory', 'accessory', [
    ['off', 113, 'Take everything off'], ['custom-image', 114, 'Custom image'],
    ['santa-hat', 500, 'Santa hat'], ['party-hat', 501, 'Party hat'], ['crown', 502, 'Crown'],
    ['top-hat', 503, 'Top hat'], ['beanie', 504, 'Beanie'], ['flower-crown', 505, 'Flower crown'],
    ['cat-ears', 506, 'Cat ears'], ['halo', 507, 'Halo'], ['headphones', 508, 'Headphones'],
    ['bow', 509, 'Bow'], ['flower', 510, 'Flower'], ['sunglasses', 511, 'Sunglasses'],
    ['round-glasses', 512, 'Round glasses'], ['scarf', 513, 'Scarf'], ['bowtie', 514, 'Bowtie'], ['cat-tail', 515, 'Cat tail']
  ]),
  ...g('gun', 'gun', [
    ['on', 116, 'Gun mode'], ['pistol', 620, 'Pistol'], ['shotgun', 621, 'Shotgun'],
    ['machine-gun', 622, 'Machine gun'], ['sound', 117, 'Gunshot sound'],
    ['clean-blood', 118, 'Clean up the blood'], ['revive', 121, 'Revive and patch up everyone']
  ]),
  ...g('gravity', 'gravity', [['normal', 300, 'Gravity: Normal'], ['moon', 301, 'Gravity: Moon'], ['heavy', 302, 'Gravity: Heavy'], ['zero-g', 303, 'Gravity: Zero-G']]),
  ...g('bounce', 'bounce', [['dead-weight', 310, 'Bounciness: Dead weight'], ['low', 311, 'Bounciness: Low'], ['normal', 312, 'Bounciness: Normal'], ['bouncy', 313, 'Bounciness: Bouncy'], ['super-bouncy', 314, 'Bounciness: Super bouncy']]),
  ...g('throw', 'throw', [['gentle', 320, 'Throw power: Gentle'], ['normal', 321, 'Throw power: Normal'], ['strong', 322, 'Throw power: Strong'], ['cannon', 323, 'Throw power: Cannon']]),
  ...g('ragdoll', 'ragdoll', [['stiff', 330, 'Ragdoll: Stiff'], ['normal', 331, 'Ragdoll: Normal'], ['floppy', 332, 'Ragdoll: Floppy'], ['very-floppy', 333, 'Ragdoll: Very floppy']]),
  ...g('time', 'time', [['normal', 340, 'Time speed: Normal'], ['half-speed', 341, 'Time speed: Half speed'], ['quarter-speed', 342, 'Time speed: Quarter speed'], ['slow-motion', 343, 'Time speed: Slow motion']]),
  ...g('friend', 'friend', [
    ['counterclockwise', 201, 'Counterclockwise'], ['mina', 202, 'Mina'], ['yottsu', 203, 'Yottsu'],
    ['brandon', 204, 'Brandon'], ['gabrielle', 205, 'Gabrielle'], ['cici', 206, 'Cici'],
    ['elia', 207, 'Elia'], ['no-name', 208, 'No Name'], ['trey', 209, 'Trey'],
    ['circuit', 210, 'Circuit'], ['pierre', 211, 'Pierre'], ['rock', 212, 'Rock'],
    ['kai', 213, 'Kai'], ['playerz', 214, 'Playerz'], ['dew', 215, 'Dew'], ['maxi', 216, 'Maxi'],
    ['aaden', 217, 'Aaden'],
    ['singus', 218, 'Singus'],
    ['burrito', 219, 'Burrito'],
    ['jason-duval', 220, 'Jason Duval'],
    ['seth', 221, 'Seth'],
    ['mace', 222, 'Mace'],
    ['affection', 223, 'Affection'],
    ['elena', 224, 'Elena'],
    ['pac', 225, 'Pac'],
    ['plum-gubby', 226, 'Plum Gubby'],
    ['sebita', 227, 'Sebita'],
    ['does-bad-things-guy', 228, 'Does Bad Things Guy'],
    ['coconut', 229, 'Coconut'],
    ['anymousxe', 230, 'anymousxe'],
    ['cryogen', 231, 'Cryogen'],
    ['elite-octagon', 232, 'Elite Octagon'],
    ['normal-guy', 233, 'The Normal Guy'],
    ['gurt', 234, 'Gurt'],
    ['skull-dude', 235, 'Skull Dude'],
    ['bread', 236, 'Bread'],
    ['s-button', 237, 'S Button'], ['websimbot', 238, 'Websim Bot'], ['sarah', 239, 'Sarah'], ['verity', 240, 'Verity'], ['99aka69', 241, '99aka69'], ['jumpline', 242, 'Jumpline'], ['rfm', 243, 'RFM'], ['taphine', 244, 'Taphine'], ['emoticon', 245, 'Emoticon'], ['janix', 246, 'Janix'], ['rudolph', 247, 'Rudolph'], ['sunds', 248, 'Loco Sunds'], ['ketchup', 249, 'Ketchup'], ['floppa', 250, 'Floppa'], ['ruby-rose', 251, 'Ruby Rose'],
    ['all', 700, 'Bring all friends']
  ])
];

// Run one right-click menu action on Clockwise. Returns false if it is not running.
window.runClockwiseMenu = id => {
  const m = window.__clockwise;
  if (!m || !m.cw || typeof m._cw_menu_cmd !== 'function') return false;
  m._cw_menu_cmd(0, id);
  return true;
};
