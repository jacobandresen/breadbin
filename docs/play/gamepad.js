// gamepad - any connected gamepad as the C64 joystick: stick or d-pad to move,
// the face buttons to fire. vc64web only offers gamepads through its own menu,
// so breadbin polls them and sends joystick commands to the emulator frame.

const DEAD = 0.4;

function axisDir(axis, negPressed, posPressed, [neg, pos, idle]) {
  if (axis > DEAD || posPressed) return pos;
  if (axis < -DEAD || negPressed) return neg;
  return idle;
}

function padState(pad) {
  const b = (i) => !!pad.buttons[i]?.pressed;
  const [ax = 0, ay = 0] = pad.axes;
  return {
    x: axisDir(ax, b(14), b(15), ['PULL_LEFT', 'PULL_RIGHT', 'RELEASE_X']),
    y: axisDir(ay, b(12), b(13), ['PULL_UP', 'PULL_DOWN', 'RELEASE_Y']),
    fire: [0, 1, 2, 3].some(b),
  };
}

/** Poll gamepads, sending { bbjoy } messages for `port()`. Returns stop(). */
export function pollGamepads(send, port) {
  let last = { x: 'RELEASE_X', y: 'RELEASE_Y', fire: false };
  let raf = 0;
  const tick = () => {
    raf = requestAnimationFrame(tick);
    const pad = [...(navigator.getGamepads?.() || [])].find(Boolean);
    if (!pad) return;
    const now = padState(pad);
    const n = port();
    const cmds = [];
    if (now.x !== last.x) cmds.push(n + now.x);
    if (now.y !== last.y) cmds.push(n + now.y);
    if (now.fire !== last.fire) cmds.push(n + (now.fire ? 'PRESS_FIRE' : 'RELEASE_FIRE'));
    last = now;
    if (cmds.length) send({ bbjoy: cmds });
  };
  tick();
  return () => cancelAnimationFrame(raf);
}
