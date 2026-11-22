%% build_MS_02_Team_49_Diagram.m
% Builds MS_02_Team_49_Diagram.slx: the Stateflow state diagram of
% Project 3 - Logic Grid Car (CSEN701, Milestone 2).
% Run it from MATLAB (type: build_MS_02_Team_49_Diagram). The .slx is saved
% next to this file and the chart opens when it is done.
%
% Notation of CSEN701 Tutorial 5 (UML and FSM):
%   * every region is a MOORE machine: the output is written INSIDE the state
%     (en: ...), the arrows carry only the input guard, a self-loop means
%     "stay", the arrow from nowhere marks the initial state;
%   * binary inputs U, guards that cover every input value (well-defined)
%     and never overlap (deterministic);
%   * reset r "at any time" like EX1.B, drawn once on a superstate border.
%
% MS_02 concepts:
%   Concurrency + Orthogonality : 5 parallel (AND) regions, one per subsystem
%   Hierarchy                   : Session, Maze, NoHand, Endgame, Active, Releasing
%   Broadcasting                : send(...) messages between the regions

model  = 'MS_02_Team_49_Diagram';
outdir = fileparts(mfilename('fullpath'));
if isempty(outdir), outdir = pwd; end
slx = fullfile(outdir, [model '.slx']);

if bdIsLoaded(model), close_system(model, 0); end
if exist(slx, 'file'), delete(slx); end

% Build, then compile once to be sure Stateflow accepts the chart.
buildModel(model, false);
[ok, why] = checkModel(model);
if ~ok
    fprintf('Check 1 failed: %s\nRebuilding with explicit message data ...\n', why);
    buildModel(model, true);
    [ok, why] = checkModel(model);
    if ~ok
        warning('The chart still does not compile: %s', why);
    end
end
if ok, fprintf('Chart compiled without errors.\n'); end

save_system(model, slx);
fprintf('Saved %s\n', slx);
try, open_system([model '/LogicGridCar']); catch, end


%% =====================================================================
function buildModel(model, useData)
% useData = false : messages are typed as double scalars in their properties
% useData = true  : additionally assign M.data before every send (fallback)

if bdIsLoaded(model), close_system(model, 0); end
new_system(model);
load_system('sflib');
add_block('sflib/Chart', [model '/LogicGridCar'], 'Position', [300 40 560 600]);
set_param(model, 'SolverType', 'Fixed-step', 'Solver', 'FixedStepDiscrete', ...
    'FixedStep', '0.01', 'StopTime', '10');

rt = sfroot;
ch = rt.find('-isa', 'Stateflow.Chart', 'Path', [model '/LogicGridCar']);
ch.ActionLanguage = 'MATLAB';
ch.ChartUpdate    = 'DISCRETE';
ch.SampleTime     = '0.01';
ch.Decomposition  = 'PARALLEL_AND';

% ---- U: binary inputs ----
inNames = {'s','c','h','a','l','v','m','e','r'};
for k = 1:numel(inNames), addData(ch, inNames{k}, 'Input', 'boolean', ''); end

% ---- Y: outputs ----
outNames = {'ui','sync','rgb','buzzer','motor','magnet','servo'};
for k = 1:numel(outNames), addData(ch, outNames{k}, 'Output', 'double', '0'); end

% ---- messages (broadcasting between the regions) ----
msgs = {'STEP','STEP_DONE','CHECK','SYNCED','DESYNC','WIN_CAR','WIN_ORB','WIN_REWARD'};
for k = 1:numel(msgs)
    mg = Stateflow.Message(ch);
    mg.Name     = msgs{k};
    mg.Scope    = 'Local';
    mg.DataType = 'double';
    try
        mg.Props.Array.Size = '1';
        mg.Props.Complexity = 'Off';
    catch
    end
end
if useData
    snd = @(n) sprintf('%s.data = 1; send(%s);', n, n);
else
    snd = @(n) sprintf('send(%s);', n);
end

% ==================== Region 1: GameFlow ====================
% code check (subsystem 1), gated step (3), wait for the camera (4), win (5)
GF = st(ch, 'GameFlow', [20 20 1110 760]);  GF.ExecutionOrder = 1;
z0 = st(GF, sprintf('z0_Keypad\nen: ui = 0;'), [70 340 150 70]);
Se = st(GF, 'Session', [290 60 820 700]);
z1 = st(Se, sprintf('z1_Denied\nen: ui = 1;'), [340 120 160 70]);
Mz = st(Se, 'Maze', [330 240 560 500]);
z2 = st(Mz, sprintf('z2_Ready\nen: ui = 2;'), [380 320 160 70]);
z3 = st(Mz, sprintf('z3_AuthFailed\nen: ui = 3;'), [690 320 170 70]);
z4 = st(Mz, sprintf('z4_Moving\nen: ui = 4;\n%s', snd('STEP')), [380 470 160 80]);
z5 = st(Mz, sprintf('z5_Verifying\nen: ui = 5;\n%s', snd('CHECK')), [690 470 170 80]);
z6 = st(Mz, sprintf('z6_DesyncPause\nen: ui = 6;'), [380 630 160 70]);
z7 = st(Se, sprintf('z7_Win\nen: ui = 7;\n%s\n%s\n%s', ...
    snd('WIN_CAR'), snd('WIN_ORB'), snd('WIN_REWARD')), [950 440 140 110]);

dflt(GF, z0);
dflt(Se, z1);
dflt(Mz, z2);
tr(GF, Se, z0, '[r]', 8, 3);                       % reset at any time (one arrow)
tr(GF, z0, Mz, '[~r & s & c]', 2, 9);              % z0: three guards cover all (r,s,c)
tr(GF, z0, z1, '[~r & s & ~c]', 1, 8);
loop(GF, z0, '[r | ~s]', 'bottom');
tr(Se, z1, Mz, '[s & c]', 6, 11);
loop(Se, z1, '[~(s & c)]', 'right');
tr(Se, Mz, z7, '[l & e]', 3, 9);                   % limit switch AND camera at END
tr(Mz, z2, z4, '[a & h]', 6, 12);                  % z2: arrow gated by the orb
tr(Mz, z2, z3, '[a & ~h]', 2, 10);
loop(Mz, z2, '[~a]', 'top');
tr(Mz, z3, z2, '[h]', 9, 3);
loop(Mz, z3, '[~h]', 'top');
tr(Mz, z4, z5, 'STEP_DONE', 3, 9);
tr(Mz, z5, z2, 'SYNCED', 11, 5);
tr(Mz, z5, z6, 'DESYNC', 7, 2);
tr(Mz, z6, z2, 'after(1, sec)', 9, 8, [352 500]);

% ==================== Region 2: OrbAuth ====================
% bio-authentication (subsystem 2): rgb 1 red, 2 green, 3 blue
OA = st(ch, 'OrbAuth', [1160 20 650 420]);  OA.ExecutionOrder = 2;
NoHand = st(OA, 'NoHand', [1200 80 300 330]);
o1 = st(NoHand, sprintf('o1_Warning\nen: rgb = 1;\nbuzzer = 1;'), [1260 140 150 80]);
o0 = st(NoHand, sprintf('o0_Silent\nen: rgb = 1;\nbuzzer = 0;'), [1260 290 150 80]);
o2 = st(OA, sprintf('o2_HandOn\nen: rgb = 2;\nbuzzer = 0;'), [1580 110 170 80]);
o3 = st(OA, sprintf('o3_Won\nen: rgb = 3;\nbuzzer = 0;'), [1580 290 170 80]);
dflt(OA, NoHand);
dflt(NoHand, o0);
tr(OA, NoHand, o3, 'WIN_ORB', 5, 7);
tr(OA, NoHand, o2, '[h]', 2, 9);
tr(NoHand, o1, o0, 'after(3, sec)', 6, 12);
loop(NoHand, o0, '[~h]', 'bottom');
tr(OA, o2, o3, 'WIN_ORB', 6, 12);
tr(OA, o2, o1, '[~h]', 8, 3);
loop(OA, o2, '[h]', 'top');
tr(OA, o3, o0, '[r]', 9, 3);
loop(OA, o3, '[~r]', 'right');

% ==================== Region 3: CarDrive ====================
% H-bridge + 2 DC motors (subsystem 3): motor 1 one step, -1 back, 0 stop
CD = st(ch, 'CarDrive', [20 820 1120 300]);  CD.ExecutionOrder = 3;
c0 = st(CD, sprintf('c0_Stopped\nen: motor = 0;'), [70 930 150 70]);
c1 = st(CD, sprintf('c1_Driving\nen: motor = 1;'), [360 930 150 70]);
EG = st(CD, 'Endgame', [620 860 500 240]);
c2 = st(EG, sprintf('c2_Halt\nen: motor = 0;'), [660 940 120 70]);
c3 = st(EG, sprintf('c3_StepBack\nen: motor = -1;'), [860 940 130 70]);
c4 = st(EG, sprintf('c4_Parked\nen: motor = 0;'), [860 1030 130 60]);
dflt(CD, c0);
dflt(EG, c2);
tr(CD, EG, c0, '[r]', 11, 12, [450 845]);
tr(CD, c0, EG, 'WIN_CAR', 6, 8, [380 1085]);
tr(CD, c0, c1, 'STEP', 2, 10);
tr(CD, c1, c0, '[r]', 7, 5, [290 1045]);           % reset cancels the step
tr(CD, c1, EG, 'WIN_CAR', 3, 9);
tr(CD, c1, c0, sprintf('after(0.8, sec){%s}', snd('STEP_DONE')), 8, 4);
tr(EG, c2, c3, 'after(2, sec)', 3, 9);
tr(EG, c3, c4, 'after(0.8, sec)', 6, 12);

% ==================== Region 4: Vision ====================
% ArUco position check (subsystem 4): sync 1 SYNCED, 2 DESYNC, 3 NOT VISIBLE
VI = st(ch, 'Vision', [1160 470 650 360]);  VI.ExecutionOrder = 4;
v0 = st(VI, sprintf('v0_Waiting\nen: sync = 0;'), [1210 560 140 70]);
Ac = st(VI, 'Active', [1400 510 390 300]);
v1 = st(Ac, sprintf('v1_Evaluating\nen: sync = 0;'), [1450 590 150 70]);
v2 = st(Ac, sprintf('v2_Synced\nen: sync = 1;\n%s', snd('SYNCED')), [1650 520 130 70]);
v3 = st(Ac, sprintf('v3_Desync\nen: sync = 2;\n%s', snd('DESYNC')), [1650 690 130 70]);
v4 = st(Ac, sprintf('v4_Hidden\nen: sync = 3;'), [1450 720 150 70]);
dflt(VI, v0);
dflt(Ac, v1);
tr(VI, Ac, v0, '[r]', 8, 6);
tr(VI, v0, v1, 'CHECK', 3, 10);
tr(Ac, v1, v2, '[v & m]', 1, 9);                   % v1: three guards cover all (v,m)
tr(Ac, v1, v3, '[v & ~m]', 4, 9);
tr(Ac, v1, v4, '[~v]', 7, 11);
tr(Ac, v2, v1, 'CHECK', 8, 3);
tr(Ac, v3, v1, 'CHECK', 10, 3);
tr(Ac, v4, v1, '[v]', 1, 5);
loop(Ac, v4, '[~v]', 'left');

% ==================== Region 5: Reward ====================
% electromagnet + servo (subsystem 5)
RW = st(ch, 'Reward', [1160 860 650 260]);  RW.ExecutionOrder = 5;
w0 = st(RW, sprintf('w0_Armed\nen: magnet = 1;\nservo = 0;'), [1210 940 160 80]);
Rl = st(RW, 'Releasing', [1430 900 360 200]);
w1 = st(Rl, sprintf('w1_Drop\nen: magnet = 0;\nservo = 90;'), [1470 960 130 80]);
w2 = st(Rl, sprintf('w2_Done\nen: magnet = 0;\nservo = 0;'), [1660 960 110 80]);
dflt(RW, w0);
dflt(Rl, w1);
tr(RW, Rl, w0, '[r]', 8, 4);
tr(RW, w0, Rl, 'WIN_REWARD', 2, 10);
tr(Rl, w1, w2, 'after(2, sec)', 3, 9);

% ==================== Legend ====================
an = Stateflow.Annotation(ch);
an.Position = [20 1150 1790 120];
an.Text = strjoin({
'LOGIC GRID CAR (MS_02). Drawn like Tutorial 5: every region is a MOORE machine - output inside the state, input guard on the arrow, self-loop = stay, arrow from nowhere = initial state, ~ = NOT.'
'U:  s START pressed | c code = 4915 | h hand on orb | a arrow pressed | l limit switch | v ArUco marker visible | m camera cell = virtual cell | e camera sees END cell | r reset'
'Y:  ui = web screen (number of the GameFlow state) | rgb 1 red, 2 green, 3 blue | buzzer | motor 1 one step, -1 back, 0 stop | sync 1 SYNCED, 2 DESYNC, 3 NOT VISIBLE | magnet | servo (deg)'
'CONCURRENCY + ORTHOGONALITY: 5 parallel regions (dashed). HIERARCHY: Session, Maze, NoHand, Endgame, Active, Releasing - one [r] on a border resets every state inside.'
'BROADCASTING: STEP GameFlow->CarDrive, STEP_DONE CarDrive->GameFlow, CHECK GameFlow->Vision, SYNCED / DESYNC Vision->GameFlow, WIN_CAR / WIN_ORB / WIN_REWARD GameFlow->CarDrive / OrbAuth / Reward.'
}, newline);

% ---- plain input / output ports so the chart compiles without warnings ----
ph = get_param([model '/LogicGridCar'], 'PortHandles');
for k = 1:numel(inNames)
    p = get_param(ph.Inport(k), 'Position');
    add_block('simulink/Sources/In1', [model '/' inNames{k}], ...
        'Position', [p(1)-120, p(2)-7, p(1)-90, p(2)+7], ...
        'OutDataTypeStr', 'boolean', 'PortDimensions', '1', 'SampleTime', '0.01');
    add_line(model, [inNames{k} '/1'], sprintf('LogicGridCar/%d', k));
end
for k = 1:numel(outNames)
    p = get_param(ph.Outport(k), 'Position');
    add_block('simulink/Sinks/Out1', [model '/' outNames{k}], ...
        'Position', [p(1)+90, p(2)-7, p(1)+120, p(2)+7]);
    add_line(model, sprintf('LogicGridCar/%d', k), [outNames{k} '/1']);
end
end

%% =====================================================================
function [ok, why] = checkModel(model)
% Compile the model once (like Ctrl+D) and report any error.
ok = true; why = '';
try
    feval(model, [], [], [], 'compile');
    feval(model, [], [], [], 'term');
catch err
    ok = false;
    why = err.message;
    try, feval(model, [], [], [], 'term'); catch, end
end
end

%% ================= helpers =================
function d = addData(parent, name, scope, type, init)
    d = Stateflow.Data(parent);
    d.Name = name;
    d.Scope = scope;
    d.DataType = type;
    d.Props.Array.Size = '1';
    if ~isempty(init), d.Props.InitialValue = init; end
end

function s = st(parent, label, pos)
    s = Stateflow.State(parent);
    s.LabelString = label;
    s.Position = pos;
end

function t = dflt(parent, dst)
    % arrow from nowhere = initial state. It starts 20 px left of the state;
    % every state that gets one has >= 20 px free space on its left.
    t = Stateflow.Transition(parent);
    t.Destination = dst;
    t.DestinationOClock = 9;
    p = dst.Position;
    t.SourceEndpoint = [p(1) - 20, p(2) + p(4)/2];
    t.Midpoint       = [p(1) - 10, p(2) + p(4)/2];
end

function t = tr(parent, src, dst, label, so, dO, mid)
    t = Stateflow.Transition(parent);
    t.Source = src;
    t.Destination = dst;
    t.LabelString = label;
    if nargin >= 5 && ~isempty(so), t.SourceOClock = so; end
    if nargin >= 6 && ~isempty(dO), t.DestinationOClock = dO; end
    if nargin >= 7 && ~isempty(mid), t.Midpoint = mid; end
end

function t = loop(parent, s, label, side)
    % self-loop = "stay" arrow
    t = Stateflow.Transition(parent);
    t.Source = s;
    t.Destination = s;
    t.LabelString = label;
    p = s.Position;
    cx = p(1) + p(3)/2;  cy = p(2) + p(4)/2;
    switch side
        case 'top',    t.SourceOClock = 11; t.DestinationOClock = 1; t.Midpoint = [cx, p(2) - 28];
        case 'bottom', t.SourceOClock = 7;  t.DestinationOClock = 5; t.Midpoint = [cx, p(2) + p(4) + 28];
        case 'left',   t.SourceOClock = 10; t.DestinationOClock = 8; t.Midpoint = [p(1) - 28, cy];
        case 'right',  t.SourceOClock = 2;  t.DestinationOClock = 4; t.Midpoint = [p(1) + p(3) + 28, cy];
    end
end
