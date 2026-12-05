#!/usr/bin/env python3
"""Generate plugin/Source/ParamTable.h from the firmware sources.

Reads the parameter enum (Parameters.h), the per-parameter type table
(parameter_dtypes in the upstream menu.c), the option lists (MenuText.h),
the modulation target list (Cc2Text.c) and the init kit (initKit.c), so the
plugin's parameter set always matches the firmware it embeds.

Usage: gen_params.py <upstream Core dir> <engine/firmware dir> <output header>
GPL-3.0-only.
"""
import re, sys

core, fw, out = sys.argv[1], sys.argv[2], sys.argv[3]

def strip_comments(s):
    # one pass, so '//**' line comments are not mistaken for block comments
    return re.sub(r'//[^\n]*|/\*.*?\*/', '', s, flags=re.S)

# ---- parameter enum --------------------------------------------------------
src = strip_comments(open(f'{fw}/Inc/Parameters.h').read())
body = re.search(r'enum\s+ParamEnums\s*\{(.*?)\};', src, re.S).group(1)
params, idx = {}, 0
order = []
for tok in [t.strip() for t in body.split(',') if t.strip()]:
    m = re.match(r'(\w+)\s*(?:=\s*(\w+))?$', tok)
    name, val = m.group(1), m.group(2)
    if val is not None:
        idx = int(val, 0) if val[0].isdigit() else params[val]
    params[name] = idx
    order.append((name, idx))
    idx += 1
END = params['END_OF_SOUND_PARAMETERS']
by_index = {}
for name, i in order:
    if i < END and i not in by_index:
        by_index[i] = name
# PAR_MOD_WHEEL aliases PAR_OSC_WAVE_DRUM1 (=1): prefer the sound parameter
by_index[1] = 'PAR_OSC_WAVE_DRUM1'

# ---- dtypes ------------------------------------------------------------------
menu_c = open(f'{core}/Src/menu/menu.c', encoding='latin-1').read()
tbl = re.search(r'parameter_dtypes\[NUM_PARAMS\]\s*=\s*\{(.*?)\n\};', menu_c, re.S).group(1)
dtypes = [t.strip() for t in strip_comments(tbl).split(',') if t.strip()]

# ---- option lists -----------------------------------------------------------
mt = open(f'{fw}/Inc/menu/MenuText.h', encoding='latin-1').read()
menu_ids = {m.group(1): int(m.group(2)) for m in re.finditer(r'#define\s+(MENU_\w+)\s+(\d+)', mt)}
arrays = {}
for m in re.finditer(r'const\s+char\s+(\w+)\[\]\[\d+\]\s*=\s*\{(.*?)\n\};', mt, re.S):
    items = re.findall(r'\{\s*"([^"]*)"\s*\}', strip_comments(m.group(2)))
    count = re.search(r'\{\s*(\d+)\s*\}', strip_comments(m.group(2)))
    arrays[m.group(1)] = items[:int(count.group(1))] if count else items
menu_arrays = {
    'MENU_FILTER': 'filterTypes', 'MENU_WAVEFORM': 'waveformNames', 'MENU_AUDIO_OUT': 'outputNames',
    'MENU_ROLL_RATES': 'rollRateNames', 'MENU_SYNC_RATES': 'syncRateNames', 'MENU_LFO_WAVES': 'lfoWaveNames',
    'MENU_RETRIGGER': 'retriggerNames', 'MENU_TRANS': 'transientNames', 'MENU_MIX_FM': 'mixFmNames',
    'MENU_FX': 'fxNames', 'MENU_DIST': 'distNames', 'MENU_RATIO': 'ratioNames', 'MENU_DELAY': 'delayNames',
    'MENU_REVERB': 'reverbNames', 'MENU_AUDIO_OUT_FX': 'outputNamesFx',
}
OPTION_LABELS = {  # expand the 3-letter LCD abbreviations for a desktop UI
    'Sin': 'Sine', 'Tri': 'Triangle', 'Saw': 'Saw', 'Rec': 'Square', 'Noi': 'Noise', 'PWM': 'PWM',
    'St1': 'Main', 'St2': 'Out 2', 'L1': 'Main L', 'R1': 'Main R', 'L2': 'Out 2 L', 'R2': 'Out 2 R', 'FX': 'FX bus',
    'LP': 'Lowpass', 'HP': 'Highpass', 'BP': 'Bandpass', 'UBP': 'Unity BP', 'Nch': 'Notch', 'Pek': 'Peak',
    'LP2': 'Lowpass 2', 'off': 'Off', 'mix': 'Mix', 'fm': 'FM',
    'sin': 'Sine', 'tri': 'Triangle', 'sup': 'Saw up', 'sdn': 'Saw down', 'sqr': 'Square', 'rnd': 'Random',
    'xup': 'Exp up', 'xdn': 'Exp down', 'v1': 'Drum 1', 'v2': 'Drum 2', 'v3': 'Drum 3', 'v4': 'Snare',
    'v5': 'Cymbal', 'v6': 'Hi-hat',
    'Snp': 'Snap', 'Ofs': 'Offset', 'Clk': 'Click', 'Ck2': 'Click 2', 'Tik': 'Tick', 'Kik': 'Kick', 'Rim': 'Rim',
    'drv': 'Drive', 'rng': 'Ring mod', 'cmp': 'Compressor', 'del': 'Delay', 'tub': 'Tube', 'fld': 'Fold',
    'clp': 'Clip', 'Plt': 'Plate', 'Del': 'Delay', 'Pp': 'Ping-pong',
    'Drp': 'Drop', 'Hat': 'Hat', 'Clp': 'Clap', 'Kk2': 'Kick 2', 'Snr': 'Snare', 'Tom': 'Tom', 'Sp2': 'Snap 2',
}

# ---- modulation targets -----------------------------------------------------
cc = strip_comments(open(f'{fw}/Src/menu/Cc2Text.c', encoding='latin-1').read())
mt_body = re.search(r'const\s+ModTarg\s+modTargets\[\]\s*=\s*\{(.*?)\n\s*\};', cc, re.S).group(1)
mod_targets = re.findall(r'\{\s*\w+\s*,\s*(\w+)\s*\}', mt_body)

# ---- init kit ----------------------------------------------------------------
ik = strip_comments(open(f'{fw}/Src/Preset/initKit.c').read())
kit = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', re.search(r'\{(.*)\}', ik, re.S).group(1))][8:]

# ---- human readable names ---------------------------------------------------
VOICES = ['Drum 1', 'Drum 2', 'Drum 3', 'Snare', 'Cymbal', 'Hi-hat']
def voice_of(n):
    return VOICES[n - 1]

RULES = [
    (r'PAR_OSC_WAVE_DRUM(\d)', lambda m: (int(m[1]), 'Osc', 'Waveform')),
    (r'PAR_OSC_WAVE_SNARE', lambda m: (4, 'Osc', 'Waveform')),
    (r'PAR_WAVE1_CYM', lambda m: (5, 'Osc', 'Waveform')),
    (r'PAR_WAVE1_HH', lambda m: (6, 'Osc', 'Waveform')),
    (r'PAR_COARSE(\d)', lambda m: (int(m[1]), 'Osc', 'Coarse')),
    (r'PAR_FINE(\d)', lambda m: (int(m[1]), 'Osc', 'Fine')),
    (r'PAR_PWM_(\d)', lambda m: (int(m[1]), 'Osc', 'PWM')),
    (r'PAR_MOD_WAVE_DRUM(\d)', lambda m: (int(m[1]), 'FM', 'Mod waveform')),
    (r'PAR_WAVE2_CYM', lambda m: (5, 'FM', 'Mod 1 waveform')),
    (r'PAR_WAVE3_CYM', lambda m: (5, 'FM', 'Mod 2 waveform')),
    (r'PAR_WAVE2_HH', lambda m: (6, 'FM', 'Mod 1 waveform')),
    (r'PAR_WAVE3_HH', lambda m: (6, 'FM', 'Mod 2 waveform')),
    (r'PAR_NOISE_FREQ1', lambda m: (4, 'Osc', 'Noise freq')),
    (r'PAR_MIX1', lambda m: (4, 'Osc', 'Noise mix')),
    (r'PAR_MOD_OSC_F(\d)_CYM', lambda m: (5, 'FM', f'Mod {m[1]} freq')),
    (r'PAR_MOD_OSC_GAIN(\d)_CYM', lambda m: (5, 'FM', f'Mod {m[1]} amount')),
    (r'PAR_MOD_OSC_F(\d)', lambda m: (6, 'FM', f'Mod {m[1]} freq')),
    (r'PAR_MOD_OSC_GAIN(\d)', lambda m: (6, 'FM', f'Mod {m[1]} amount')),
    (r'PAR_FILTER_FREQ_(\d)', lambda m: (int(m[1]), 'Filter', 'Cutoff')),
    (r'PAR_RESO_(\d)', lambda m: (int(m[1]), 'Filter', 'Resonance')),
    (r'PAR_FILTER_DRIVE_(\d)', lambda m: (int(m[1]), 'Filter', 'Drive')),
    (r'PAR_FILTER_TYPE_(\d)', lambda m: (int(m[1]), 'Filter', 'Type')),
    (r'PAR_VELOA(\d)', lambda m: (int(m[1]), 'Amp EG', 'Attack')),
    (r'PAR_VELOD6_CLOSED', lambda m: (6, 'Amp EG', 'Decay closed')),
    (r'PAR_VELOD6_OPEN', lambda m: (6, 'Amp EG', 'Decay open')),
    (r'PAR_VELOD(\d)', lambda m: (int(m[1]), 'Amp EG', 'Decay')),
    (r'PAR_VOL_SLOPE(\d)', lambda m: (int(m[1]), 'Amp EG', 'Slope')),
    (r'PAR_REPEAT(\d)', lambda m: (int(m[1]), 'Amp EG', 'Repeat')),
    (r'PAR_MOD_EG(\d)', lambda m: (int(m[1]), 'Mod EG', 'Decay')),
    (r'PAR_MODAMNT(\d)', lambda m: (int(m[1]), 'Mod EG', 'Pitch amount')),
    (r'PAR_PITCH_SLOPE(\d)', lambda m: (int(m[1]), 'Mod EG', 'Slope')),
    (r'PAR_FMAMNT(\d)', lambda m: (int(m[1]), 'FM', 'Amount')),
    (r'PAR_FM_FREQ(\d)', lambda m: (int(m[1]), 'FM', 'Freq')),
    (r'PAR_MIX_MOD_(\d)', lambda m: (int(m[1]), 'FM', 'Mode')),
    (r'PAR_VOL(\d)', lambda m: (int(m[1]), 'Mix', 'Volume')),
    (r'PAR_PAN(\d)', lambda m: (int(m[1]), 'Mix', 'Pan')),
    (r'PAR_DRIVE(\d)', lambda m: (int(m[1]), 'Mix', 'Drive')),
    (r'PAR_SNARE_DISTORTION', lambda m: (4, 'Mix', 'Drive')),
    (r'PAR_CYMBAL_DISTORTION', lambda m: (5, 'Mix', 'Drive')),
    (r'PAR_HAT_DISTORTION', lambda m: (6, 'Mix', 'Drive')),
    (r'PAR_VOICE_DECIMATION_ALL', lambda m: (0, 'Global', 'Sample rate (all)')),
    (r'PAR_VOICE_DECIMATION(\d)', lambda m: (int(m[1]), 'Mix', 'Sample rate')),
    (r'PAR_AUDIO_OUT(\d)', lambda m: (int(m[1]), 'Mix', 'Output')),
    (r'PAR_FREQ_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Rate')),
    (r'PAR_AMOUNT_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Amount')),
    (r'PAR_WAVE_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Waveform')),
    (r'PAR_VOICE_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Target voice')),
    (r'PAR_TARGET_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Target')),
    (r'PAR_RETRIGGER_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Retrigger')),
    (r'PAR_SYNC_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Sync')),
    (r'PAR_OFFSET_LFO(\d)', lambda m: (int(m[1]), 'LFO', 'Phase offset')),
    (r'PAR_VOLUME_MOD_ON_OFF(\d)', lambda m: (int(m[1]), 'Velocity', 'Velocity to volume')),
    (r'PAR_VELO_MOD_AMT_(\d)', lambda m: (int(m[1]), 'Velocity', 'Mod amount')),
    (r'PAR_VEL_DEST_(\d)', lambda m: (int(m[1]), 'Velocity', 'Mod target')),
    (r'PAR_TRANS(\d)_VOL', lambda m: (int(m[1]), 'Click', 'Volume')),
    (r'PAR_TRANS(\d)_WAVE', lambda m: (int(m[1]), 'Click', 'Waveform')),
    (r'PAR_TRANS(\d)_FREQ', lambda m: (int(m[1]), 'Click', 'Pitch')),
    (r'PAR_FX_TYPE', lambda m: (0, 'FX', 'Type')),
    (r'PAR_FX_ROUTING', lambda m: (0, 'FX', 'Output')),
    (r'PAR_FX_DRY_WET', lambda m: (0, 'FX', 'Dry/wet')),
    (r'PAR_FX_DIST_TYPE', lambda m: (0, 'FX', 'Distortion type')),
    (r'PAR_FX_P(\d)', lambda m: (0, 'FX', f'Param {m[1]}')),
    (r'PAR_FX_RATIO', lambda m: (0, 'FX', 'Ratio')),
    (r'PAR_FX_WAVE', lambda m: (0, 'FX', 'Ring mod wave')),
    (r'PAR_FX_REVERB_TYPE', lambda m: (0, 'FX', 'Reverb type')),
    (r'PAR_FX_DELAY_TYPE', lambda m: (0, 'FX', 'Delay type')),
]
SKIP = re.compile(r'PAR_NONE|PAR_NRPN_|PAR_BANK_CHANGE|PAR_UNUSED_|PAR_MORPH_KIT_DEST|PAR_MOD_WHEEL')

def describe(name):
    for pat, fn in RULES:
        m = re.fullmatch(pat, name)
        if m:
            return fn(m)
    return None

def label_for(name):
    d = describe(name)
    if not d:
        return name
    v, sec, lab = d
    prefix = {'Osc': '', 'Mix': '', 'Global': '', 'FX': 'FX ', 'Amp EG': 'Amp ', 'Mod EG': 'Pitch EG ',
              'Filter': 'Filter ', 'Click': 'Click ', 'LFO': 'LFO ', 'Velocity': 'Vel ', 'FM': 'FM '}[sec]
    if lab.startswith(prefix.strip()):
        prefix = ''
    return (voice_of(v) + ' ' if v else '') + prefix + lab

def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

choice_lists, rows, missing = {}, [], []
def choice_ref(key, labels):
    if key not in choice_lists:
        choice_lists[key] = labels
    return key

mod_target_labels = ['Off'] + [label_for(t) if t != 'PAR_NONE' else 'Off' for t in mod_targets[1:]]
mod_target_labels[1] = 'Sample rate (all)'

for i in range(1, END):
    name = by_index.get(i)
    if not name or SKIP.fullmatch(name) or SKIP.match(name):
        continue
    d = describe(name)
    if d is None:
        missing.append(name); continue
    voice, section, lab = d
    dt = dtypes[i]
    lo, hi, kind, choices, disp = 0, 127, 'Int', 'nullptr', 0
    m = re.match(r'DTYPE_MENU\s*\|\s*\(\s*(MENU_\w+)\s*<<\s*8\s*\)', dt)
    if m:
        arr = arrays[menu_arrays[m.group(1)]]
        labels = [OPTION_LABELS.get(x.strip(), x.strip()) for x in arr]
        if m.group(1) == 'MENU_FILTER':
            pass
        ref = choice_ref(menu_arrays[m.group(1)], labels)
        kind, hi, choices = 'Choice', len(labels) - 1, f'k_{ref}'
    elif dt in ('DTYPE_ON_OFF', 'DTYPE_0b1'):
        kind, hi = 'Bool', 1
    elif dt == 'DTYPE_PM63':
        kind = 'Bipolar'
        disp = 60 if name.startswith(('PAR_COARSE', 'PAR_FM_FREQ', 'PAR_MOD_OSC_F')) else 63
    elif dt == 'DTYPE_0B100':
        hi = 100
    elif dt == 'DTYPE_0B15':
        hi = 15
    elif dt == 'DTYPE_1B16':
        lo, hi = 1, 16
    elif dt == 'DTYPE_1B64':
        lo, hi = 1, 64
    elif dt == 'DTYPE_VOICE_LFO':
        lo, hi, kind, choices = 1, 6, 'Choice', 'k_voiceNames'
    elif dt in ('DTYPE_TARGET_SELECTION_LFO', 'DTYPE_TARGET_SELECTION_VELO'):
        kind, hi, choices = 'Choice', len(mod_target_labels) - 1, 'k_modTargets'
    elif dt in ('DTYPE_0B127', 'DTYPE_0B255', 'DTYPE_NOTE_NAME', 'DTYPE_PM100'):
        pass
    else:
        raise SystemExit(f'unhandled dtype {dt} for {name}')
    if hi <= lo:
        continue  # single-option menus (e.g. only one reverb type) are not real parameters
    default = kit[i] if i < len(kit) else 0
    if kind == 'Choice' and choices == 'k_voiceNames':
        default = min(max(default, 1), 6)
    default = min(max(default, lo), hi)
    group = voice_of(voice) if voice else ('FX' if section == 'FX' else 'Global')
    pid = name[4:].lower()
    rows.append(f'    {{ {i:3d}, {cstr(pid)}, {cstr(label_for(name))}, {cstr(group)}, {cstr(section)}, '
                f'{lo}, {hi}, {default}, ParamKind::{kind}, {choices}, {disp} }},')

names = [r.split('", "')[1] for r in rows]
dups = {n for n in names if names.count(n) > 1}
if dups:
    raise SystemExit('duplicate parameter names: ' + ', '.join(sorted(dups)))
if missing:
    raise SystemExit('no name rule for: ' + ', '.join(missing))

with open(out, 'w') as f:
    f.write('// GENERATED by tools/gen_params.py from the LXR firmware sources. Do not edit.\n')
    f.write('// SPDX-License-Identifier: GPL-3.0-only\n#pragma once\n#include "ParamTypes.h"\n\nnamespace paramtable {\n\n')
    for key, labels in choice_lists.items():
        f.write(f'inline const char* const k_{key}[] = {{ ' + ', '.join(cstr(x) for x in labels) + ' };\n')
    f.write('inline const char* const k_voiceNames[] = { "", ' + ', '.join(cstr(v) for v in VOICES) + ' };\n')
    f.write('inline const char* const k_modTargets[] = {\n    ' +
            ',\n    '.join(cstr(x) for x in mod_target_labels) + ' };\n\n')
    f.write(f'constexpr int kNumEngineParams = {END};\n\n')
    f.write('inline const ParamInfo kParams[] = {\n' + '\n'.join(rows) + '\n};\n\n')
    f.write('} // namespace paramtable\n')
print(f'{len(rows)} parameters, {len(mod_target_labels)} mod targets -> {out}')
