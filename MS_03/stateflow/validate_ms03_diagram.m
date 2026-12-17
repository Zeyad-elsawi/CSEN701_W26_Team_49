function allPassed = validate_ms03_diagram(slx)
%VALIDATE_MS03_DIAGRAM  Simulate MS_03_Team_49_Diagram.slx and check its behaviour.
%
%   validate_ms03_diagram        loads ../MS_03_Team_49_Diagram.slx
%   validate_ms03_diagram(file)  loads the given .slx (build_ms03_diagram passes
%                                its local temp copy)
%
%   Checks that every chart function has a body, runs the built-in test
%   scenario and compares the outputs with what the MS_03 spec requires at ~110
%   points in time. Prints a PASS/FAIL table plus a timeline of state and
%   message changes. Paste the whole output back if anything fails.

if nargin < 1
    here = fileparts(mfilename('fullpath'));
    slx  = fullfile(fileparts(here), 'MS_03_Team_49_Diagram.slx');
end
% isfile, not exist(...,'file'): exist reports 4 (not 2) for Simulink models.
if ~isfile(slx)
    error('validate_ms03_diagram:missing', '%s not found. Run build_ms03_diagram first.', slx);
end
[~, mdl] = fileparts(slx);       % a model's name is always its file name
if bdIsLoaded(mdl)
    close_system(mdl, 0);
end
loadWithRetry(slx);
cleanup = onCleanup(@() close_system(mdl, 0));

fprintf('\n=== Static checks ===\n');
bd = find(sfroot, '-isa', 'Simulink.BlockDiagram', 'Name', mdl);
ch = bd.find('-isa', 'Stateflow.Chart');
fcns = ch.find('-isa', 'Stateflow.EMFunction');
staticOk = true;
for k = 1:numel(fcns)
    lines = strtrim(strsplit(fcns(k).Script, newline));
    code  = lines(~cellfun(@isempty, lines) & ~startsWith(lines, '%'));
    if numel(code) < 2                                 % signature + at least one statement
        fprintf('  FAIL  function %s has no code\n', fcns(k).Name);
        staticOk = false;
    end
end
fprintf('  %d chart functions, all with code: %s\n', numel(fcns), passStr(staticOk));

lr = ch.find('-isa', 'Stateflow.Data', 'Name', 'LEFT_RIGHT_MOVES_FORWARD');
if ~isempty(lr) && str2double(lr.Props.InitialValue) ~= 0
    warning(['LEFT_RIGHT_MOVES_FORWARD = 1: the built-in scenario was written for ' ...
             'pivot-in-place, so the LEFT/RIGHT and later position checks will differ.']);
end

fprintf('\n=== Simulation ===\n');
out  = sim(mdl);
yout = out.yout;
fprintf('  Simulated %s s without errors.\n', get_param(mdl, 'StopTime'));

% time   signal         expected   what it proves
P = {
    0.3  'ui'           0   'boot: keypad locked'
    0.3  'ui_msg'       0   'boot: no message'
    0.3  'rgb'          1   'boot: no hand -> red'
    0.3  'buzzer'       0   'boot: silent'
    0.3  'magnet'       1   'solenoid holds the plate during the game'
    0.3  'servo'        0   'servo closed'
    0.3  'motor_cmd'    0   'motors stopped'
    0.7  'ui_msg'       2   'wrong code 1111 -> CODE INVALID'
    0.7  'ui'           0   'still on the keypad'
    1.3  'ui'           5   'unlocked, camera not seen -> MARKER_LOST'
    1.3  'ui_msg'       6   'car NOT VISIBLE'
    1.3  'sync'         3   'vision: not visible'
    1.8  'ui'           1   'marker found -> READY'
    1.8  'ui_msg'       4   'SYNCED'
    1.8  'sync'         1   'vision: synced'
    1.8  'pos_row'      2   'virtual car on START row (2,1)'
    1.8  'pos_col'      1   'virtual car on START col (2,1)'
    1.8  'pos_heading'  0   'facing north'
    2.2  'ui_msg'       3   'UP without hand -> AUTHENTICATION FAILED'
    2.2  'ui'           1   'no motion while not authenticated'
    2.2  'motor_cmd'    0   'motors stay off'
    2.7  'rgb'          2   'hand on orb -> green'
    2.9  'lcd_msg'      3   'display task shows the last message (500 ms refresh)'
    3.2  'ui_msg'       11  'UP into wall (1,1)-(2,1) -> ERR WALL_BLOCKED'
    3.2  'ui'           1   'move rejected, still READY'
    3.2  'motor_cmd'    0   'no motion into a wall'
    3.2  'pos_row'      2   'position unchanged'
    3.5  'ui_msg'       8   'DOWN off the grid -> ERR OUT_OF_BOUNDS'
    3.5  'ui'           1   'move rejected, still READY'
    3.8  'ui_msg'       9   'invalid move value 9 -> ERR BAD_CMD'
    4.2  'ui'           2   'LEFT -> MOVING'
    4.2  'motor_cmd'    3   'pivot left'
    4.2  'motor_l'      -255 'left wheel back (car_turn_left, untrimmed)'
    4.2  'motor_r'      255 'right wheel forward'
    5.4  'motor_cmd'    3   'left pivot still running (1600 ms)'
    5.9  'ui'           1   'pivot done + camera agrees -> READY'
    5.9  'pos_heading'  3   'now facing west'
    5.9  'pos_col'      1   'pivot in place: same cell'
    5.9  'sync'         1   'SYNCED'
    6.2  'ui'           2   'UP -> MOVING'
    6.2  'motor_cmd'    1   'forward step'
    6.2  'motor_l'      180 'left wheel forward, trimmed (DRIVE_LEFT_PWM)'
    6.2  'motor_r'      255 'right wheel forward, trimmed (DRIVE_RIGHT_PWM)'
    6.8  'motor_cmd'    1   'forward step still running (900 ms)'
    7.2  'ui'           1   'step done + camera agrees -> READY'
    7.2  'pos_row'      2   'virtual car moved west'
    7.2  'pos_col'      0   'now in (2,0)'
    7.2  'motor_cmd'    0   'motors stopped after the step'
    7.7  'motor_cmd'    4   'RIGHT -> pivot right'
    7.7  'motor_l'      255 'left wheel forward (car_turn_right, untrimmed)'
    7.7  'motor_r'      -255 'right wheel back'
    8.6  'ui'           1   'right pivot done (850 ms)'
    8.6  'pos_heading'  0   'facing north again'
    9.9  'ui'           4   'wheel slip -> DESYNC_PAUSE'
    9.9  'ui_msg'       5   'DESYNC DETECTED'
    9.9  'pos_row'      2   'virtual car snapped back to the camera cell (2,0)'
    9.9  'pos_col'      0   ''
    9.9  'sync'         2   'vision: desync'
    10.4 'ui'           4   'UP during the 1 s pause is ignored'
    10.4 'motor_cmd'    0   'no motion during the pause'
    10.9 'ui'           1   'controls re-enabled after 1 s'
    11.2 'motor_cmd'    1   'UP accepted'
    11.4 'motor_cmd'    0   'hand removed mid-step -> motors stop immediately'
    11.4 'buzzer'       1   '3 s warning buzzer'
    11.4 'rgb'          1   'red'
    11.7 'ui'           1   'aborted step re-verified by the camera'
    11.7 'pos_row'      2   'aborted step not committed'
    11.7 'sync'         1   'SYNCED'
    11.7 'buzzer'       1   'buzzer still on'
    12.2 'ui'           5   'marker lost while idle -> paused'
    12.2 'ui_msg'       6   'car NOT VISIBLE'
    12.8 'ui'           1   'marker back -> READY'
    14.5 'buzzer'       0   'buzzer stopped after 3 s (hand still off)'
    15.0 'rgb'          2   'hand back -> green'
    16.4 'ui'           1   'step to (1,0) done'
    16.4 'pos_row'      1   'virtual car in (1,0)'
    17.7 'ui'           1   'step to END done'
    17.7 'pos_row'      0   'virtual car on END (0,0)'
    17.7 'pos_col'      0   ''
    17.7 'magnet'       1   'no reward before the limit switch'
    18.0 'ui'           2   'UP inside END allowed (inch to the limit switch)'
    18.0 'motor_cmd'    1   'forward'
    18.0 'pos_row'      0   'still END cell'
    19.0 'ui'           6   'END cell + limit switch + camera -> REWARD'
    19.0 'pos_row'      0   'virtual car on END'
    19.0 'pos_col'      0   ''
    19.0 'rgb'          3   'blue'
    19.0 'magnet'       0   'solenoid released, plate drops'
    19.0 'servo'        90  'servo at 90 deg'
    19.0 'motor_cmd'    0   'motors stopped'
    21.0 'servo'        0   'servo back to 0 after 2 s'
    21.0 'motor_cmd'    2   'one step back to reveal the plate'
    21.0 'motor_l'      -180 'left wheel reverse, trimmed'
    21.0 'motor_r'      -255 'right wheel reverse, trimmed'
    22.0 'ui'           7   'WON'
    22.0 'ui_msg'       7   'You have successfully completed the maze!'
    22.0 'motor_cmd'    0   'parked'
    22.0 'magnet'       0   'solenoid stays released until reset'
    22.0 'pos_row'      1   'step back committed: car in (1,0)'
    22.0 'pos_col'      0   ''
    22.6 'lcd_msg'      7   'LCD shows the win message'
    23.5 'ui'           0   'reset -> keypad'
    23.5 'ui_msg'       0   'message cleared'
    23.5 'magnet'       1   'solenoid re-armed'
    23.5 'servo'        0   'servo closed'
    23.5 'rgb'          2   'hand still on orb -> green'
    23.5 'pos_row'      2   'virtual car back on START (2,1)'
    23.5 'pos_col'      1   ''
    23.5 'pos_heading'  0   ''
    23.5 'motor_cmd'    0   'motors stopped'
    23.5 'sync'         0   'vision idle'
    };

fprintf('\n=== Behaviour checks ===\n');
fprintf('  %-6s %-12s %8s %8s  %-4s  %s\n', 'time', 'signal', 'expect', 'actual', '', 'meaning');
nPass = 0;
for k = 1:size(P, 1)
    [t, sig, expv, why] = P{k, :};
    got = valueAt(yout, sig, t);
    ok = abs(got - expv) < 1e-6;
    nPass = nPass + ok;
    fprintf('  %-6.1f %-12s %8g %8g  %-4s  %s\n', t, sig, expv, got, passStr(ok), why);
end
allPassed = staticOk && nPass == size(P, 1);

fprintf('\n=== Timeline ===\n');
printChanges(yout, 'ui', {'KEYPAD_LOCKED', 'READY', 'MOVING_STEP', 'WAIT_VISION', ...
    'DESYNC_PAUSE', 'MARKER_LOST', 'REWARD_SEQUENCE', 'WON'});
msgNames = {'none', 'OK KEY', 'CODE INVALID: ACCESS DENIED.', ...
    'AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE.', 'SYNCED', 'DESYNC DETECTED', ...
    'car NOT VISIBLE', 'You have successfully completed the maze!', 'ERR OUT_OF_BOUNDS', ...
    'ERR BAD_CMD', 'ERR TIMEOUT', 'ERR WALL_BLOCKED'};
printChanges(yout, 'ui_msg', msgNames);
printChanges(yout, 'lcd_msg', msgNames);
printChanges(yout, 'motor_cmd', {'STOP', 'FWD_STEP', 'BACK_STEP', 'PIVOT_LEFT', 'PIVOT_RIGHT'});

% If the LCD never updates, this says whether the Display region is running
% at all (is its tick counter advancing?) or whether lcd_show is not writing.
ticks = double(squeeze(yout{outputIndex('lcd_ticks')}.Values.Data));
fprintf('  Display region: lcd_ticks max = %g, refreshes = %d\n', ...
    max(ticks), sum(diff(ticks) < 0));
if max(ticks) == 0
    fprintf(2, '  -> counter never advanced: the Display region is not executing.\n');
elseif sum(diff(ticks) < 0) > 0
    fprintf('  -> counter is cycling, so lcd_show() is being called on schedule.\n');
end

fprintf('\n=== Result: %d / %d behaviour checks passed, static checks %s -> %s ===\n\n', ...
    nPass, size(P, 1), passStr(staticOk), passStr(allPassed));
end

function loadWithRetry(slx)
% A cloud-synced folder (MATLAB Drive) can briefly hand back a half-written
% file, which load_system reports as "Could not open source package".
for attempt = 1:4
    try
        load_system(slx);
        return;
    catch err
        d = dir(slx);
        fprintf(2, '  load attempt %d failed (%d bytes): %s\n', attempt, d(1).bytes, err.message);
        if attempt == 4
            rethrow(err);
        end
        pause(2);
    end
end
end

function idx = outputIndex(sig)
% Must match the `outputs` cell array order in build_ms03_diagram.m's
% buildHarness exactly (also enforced there via explicit 'Port' numbers),
% since Dataset element naming is not consistent across MATLAB releases.
order = {'ui', 'ui_msg', 'sync', 'rgb', 'buzzer', 'motor_cmd', 'motor_l', ...
         'motor_r', 'magnet', 'servo', 'pos_row', 'pos_col', 'pos_heading', ...
         'lcd_msg', 'lcd_ticks'};
idx = find(strcmp(order, sig), 1);
if isempty(idx)
    error('validate_ms03_diagram:unknownSignal', 'Unknown output signal "%s"', sig);
end
end

function val = valueAt(yout, sig, t)
ts = yout{outputIndex(sig)}.Values;
data = squeeze(ts.Data);
idx = find(ts.Time <= t + 1e-9, 1, 'last');
val = double(data(idx));
end

function printChanges(yout, sig, names)
ts = yout{outputIndex(sig)}.Values;
data = double(squeeze(ts.Data));
fprintf('  %s:\n', sig);
prev = NaN;
for k = 1:numel(data)
    if data(k) ~= prev
        n = data(k) + 1;
        if n >= 1 && n <= numel(names) && n == floor(n)
            label = names{n};
        else
            label = '?';
        end
        fprintf('    t = %6.2f s  %g  %s\n', ts.Time(k), data(k), label);
        prev = data(k);
    end
end
end

function s = passStr(ok)
if ok
    s = 'PASS';
else
    s = 'FAIL';
end
end
