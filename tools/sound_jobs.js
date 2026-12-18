/* ---------- sound jobs for tools/export_sounds.py ----------
   Runs inside the web game's scope. Each sound of SFX.play is rendered alone into an OfflineAudioContext, through a
   gain of 1 and without the limiter (the C mixer applies the volume and its own limiter), mono at 44.1 kHz. */
window.__sounds = {
  render: async (name, dur) => {
    const rate = 44100, ac = new OfflineAudioContext(1, Math.ceil(rate * dur), rate);
    SFX.ac = ac; SFX.out = ac.createGain(); SFX.out.gain.value = 1; SFX.out.connect(ac.destination);
    SFX.nb = null; SFX.alarm = null; SFX.echo = null; save.muted = false; /* nodes cached on the previous context */
    if (name === 'alarm') SFX.startAlarm(ALARM_TIME); /* the level 2 siren, its whole 10 s; the game starts it part-way after a pause */
    else SFX.play(name);
    const buf = await ac.startRendering();
    return Array.from(buf.getChannelData(0));
  },
};
