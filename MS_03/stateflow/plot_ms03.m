function figs = plot_ms03(saveFolder)
%PLOT_MS03  Simulate MS_03_Team_49_Diagram.slx and plot its outputs (point 3 graphs).
%
%   plot_ms03          runs the built-in 24 s test scenario, draws 3 figures and
%                      saves them as PNGs in MS_03/plots/
%   plot_ms03('')      same, but does not save anything
%   plot_ms03(folder)  saves the PNGs in the given folder
%
%   Figure 1  Game flow     inputs -> game state (ui) -> message -> vision sync
%   Figure 2  Actuators     motors, RGB LED, buzzer, electromagnet, servo
%   Figure 3  Position/LCD  virtual car pose and the 500 ms LCD refresh
%
%   Every figure has the same time axis and dotted lines at the scenario events
%   (wrong code, unlock, orb lost, desync, win, reset...), so a value can be
%   traced back to the input that caused it.

here = fileparts(mfilename('fullpath'));
ms03 = fileparts(here);
slx  = fullfile(ms03, 'MS_03_Team_49_Diagram.slx');
if nargin < 1
    saveFolder = fullfile(ms03, 'plots');
end
if ~isfile(slx)
    error('plot_ms03:missing', '%s not found. Run build_ms03_diagram first.', slx);
end

% ---------- simulate ----------
[~, mdl] = fileparts(slx);
if bdIsLoaded(mdl)
    close_system(mdl, 0);
end
loadWithRetry(slx);
cleanup = onCleanup(@() close_system(mdl, 0));
fprintf('Simulating %s ...\n', mdl);
out  = sim(mdl);
yout = out.yout;
stopT = str2double(get_param(mdl, 'StopTime'));
fprintf('Done (%g s simulated). Drawing figures.\n', stopT);

sig = @(name) getSig(yout, name);

% Scenario events (same timeline as the model InitFcn in build_ms03_diagram.m)
EV = {
    0.5  'code 1111'
    1.0  'code 4915'
    1.5  'marker seen'
    2.0  'UP, no hand'
    2.5  'hand on orb'
    3.0  'UP into wall'
    3.3  'DOWN off grid'
    3.6  'bad cmd 9'
    4.0  'LEFT'
    6.0  'UP'
    7.5  'RIGHT'
    8.8  'UP + slip'
    10.2 'UP (paused)'
    11.0 'UP'
    11.3 'hand off'
    12.0 'marker lost'
    12.5 'marker back'
    14.7 'hand on'
    15.2 'UP'
    16.6 'UP to END'
    17.8 'UP (inch)'
    18.2 'limit switch'
    23.0 'reset'
    };

uiNames  = {'KEYPAD_LOCKED', 'READY', 'MOVING_STEP', 'WAIT_VISION', ...
            'DESYNC_PAUSE', 'MARKER_LOST', 'REWARD_SEQUENCE', 'WON'};
msgNames = {'none', 'OK KEY', 'CODE INVALID', 'AUTH FAILED', 'SYNCED', ...
            'DESYNC DETECTED', 'NOT VISIBLE', 'WIN', 'ERR OUT_OF_BOUNDS', ...
            'ERR BAD_CMD', 'ERR TIMEOUT', 'ERR WALL'};
cmdNames = {'STOP', 'FWD_STEP', 'BACK_STEP', 'PIVOT_LEFT', 'PIVOT_RIGHT'};

C.blue   = [0.10 0.35 0.75];
C.orange = [0.85 0.40 0.05];
C.green  = [0.15 0.60 0.25];
C.purple = [0.50 0.25 0.65];
C.grey   = [0.40 0.40 0.40];

figs = gobjects(0);

% =====================================================================
% Figure 1: game flow
% =====================================================================
f1 = newFig('MS_03 Figure 1 - Game flow (GameFlow, OrbAuth, Vision regions)');
tl = tiledlayout(f1, 4, 1, 'TileSpacing', 'compact', 'Padding', 'compact');
title(tl, 'Figure 1 - Game flow: inputs \rightarrow game state \rightarrow message \rightarrow vision sync', 'FontWeight', 'bold');

% 1a inputs (digital lines stacked)
ax = nexttile(tl); hold(ax, 'on');
inNames = {'h (hand on orb)', 'v (ArUco visible)', 'l (limit switch)', 'r (reset)'};
inVars  = {'sc_h', 'sc_v', 'sc_l', 'sc_r'};
cols    = {C.green, C.blue, C.orange, C.purple};
gotInputs = false;
for k = 1:numel(inVars)
    ts = baseTs(inVars{k});
    if isempty(ts), continue; end
    gotInputs = true;
    off = (numel(inVars) - k) * 1.5;
    stairs(ax, [ts.Time; stopT], [double(ts.Data(:)); double(ts.Data(end))] * 1 + off, ...
        'LineWidth', 1.6, 'Color', cols{k});
end
if gotInputs
    yticks(ax, (0:numel(inVars) - 1) * 1.5 + 0.5);
    yticklabels(ax, fliplr(inNames));
    ylim(ax, [-0.3 numel(inVars) * 1.5]);
else
    text(ax, 0.5, 0.5, 'Scenario inputs not found in the base workspace', 'Units', 'normalized', 'HorizontalAlignment', 'center');
end
ylabel(ax, 'Inputs');
eventLines(ax, EV, true);
styleAx(ax, stopT);

% 1b game state
ax = nexttile(tl);
[t, y] = sig('ui');
stairs(ax, t, y, 'LineWidth', 2, 'Color', C.blue);
yticks(ax, 0:7); yticklabels(ax, uiNames); ylim(ax, [-0.5 7.5]);
ax.TickLabelInterpreter = 'none';
ylabel(ax, 'ui (game state)');
eventLines(ax, EV, false);
styleAx(ax, stopT);

% 1c message shown to the user
ax = nexttile(tl);
[t, y] = sig('ui_msg');
stairs(ax, t, y, 'LineWidth', 1.6, 'Color', C.orange);
yticks(ax, 0:11); yticklabels(ax, msgNames); ylim(ax, [-0.5 11.5]);
ax.TickLabelInterpreter = 'none'; ax.FontSize = 7;
ylabel(ax, 'ui\_msg');
eventLines(ax, EV, false);
styleAx(ax, stopT);

% 1d vision sync
ax = nexttile(tl);
[t, y] = sig('sync');
stairs(ax, t, y, 'LineWidth', 1.6, 'Color', C.purple);
yticks(ax, 0:3); yticklabels(ax, {'idle', 'SYNCED', 'DESYNC', 'NOT VISIBLE'}); ylim(ax, [-0.5 3.5]);
ylabel(ax, 'sync (Vision)');
xlabel(ax, 'time (s)');
eventLines(ax, EV, false);
styleAx(ax, stopT);
linkaxes(findobj(f1, 'Type', 'axes'), 'x');
figs(end+1) = f1;

% =====================================================================
% Figure 2: actuators
% =====================================================================
f2 = newFig('MS_03 Figure 2 - Actuators (CarDrive, OrbAuth, Reward regions)');
tl = tiledlayout(f2, 5, 1, 'TileSpacing', 'compact', 'Padding', 'compact');
title(tl, 'Figure 2 - Actuator outputs: motors, RGB LED, buzzer, electromagnet, servo', 'FontWeight', 'bold');

ax = nexttile(tl);
[t, y] = sig('motor_cmd');
stairs(ax, t, y, 'LineWidth', 2, 'Color', C.blue);
yticks(ax, 0:4); yticklabels(ax, cmdNames); ylim(ax, [-0.5 4.5]);
ax.TickLabelInterpreter = 'none';
ylabel(ax, 'motor\_cmd');
eventLines(ax, EV, true);
styleAx(ax, stopT);

ax = nexttile(tl); hold(ax, 'on');
[t, yl] = sig('motor_l'); [~, yr] = sig('motor_r');
stairs(ax, t, yl, 'LineWidth', 1.8, 'Color', C.blue);
stairs(ax, t, yr, '--', 'LineWidth', 1.8, 'Color', C.orange);
yline(ax, 0, 'Color', [0.7 0.7 0.7]);
ylim(ax, [-290 290]); yticks(ax, [-255 -180 0 180 255]);
ylabel(ax, 'wheel PWM');
legend(ax, {'motor\_l (left)', 'motor\_r (right)'}, 'Location', 'eastoutside', 'FontSize', 8);
eventLines(ax, EV, false);
styleAx(ax, stopT);

ax = nexttile(tl);
[t, y] = sig('rgb');
colorStrip(ax, t, y, stopT);
ylabel(ax, 'RGB LED');
eventLines(ax, EV, false);
styleAx(ax, stopT);

ax = nexttile(tl); hold(ax, 'on');
[t, yb] = sig('buzzer'); [~, ym] = sig('magnet');
stairs(ax, t, yb + 1.5, 'LineWidth', 1.8, 'Color', C.orange);
stairs(ax, t, ym, 'LineWidth', 1.8, 'Color', C.purple);
yticks(ax, [0 1 1.5 2.5]); yticklabels(ax, {'magnet off', 'magnet ON', 'buzzer off', 'buzzer ON'});
ylim(ax, [-0.3 2.8]);
ylabel(ax, 'buzzer / magnet');
eventLines(ax, EV, false);
styleAx(ax, stopT);

ax = nexttile(tl);
[t, y] = sig('servo');
stairs(ax, t, y, 'LineWidth', 1.8, 'Color', C.green);
ylim(ax, [-10 100]); yticks(ax, [0 90]);
ylabel(ax, 'servo (deg)');
xlabel(ax, 'time (s)');
eventLines(ax, EV, false);
styleAx(ax, stopT);
linkaxes(findobj(f2, 'Type', 'axes'), 'x');
figs(end+1) = f2;

% =====================================================================
% Figure 3: position and display
% =====================================================================
f3 = newFig('MS_03 Figure 3 - Virtual car position and LCD (GameFlow, Display regions)');
tl = tiledlayout(f3, 3, 1, 'TileSpacing', 'compact', 'Padding', 'compact');
title(tl, 'Figure 3 - Virtual car position and the 500 ms LCD refresh', 'FontWeight', 'bold');

ax = nexttile(tl); hold(ax, 'on');
[t, pr] = sig('pos_row'); [~, pc] = sig('pos_col');
stairs(ax, t, pr, 'LineWidth', 1.8, 'Color', C.blue);
stairs(ax, t, pc, '--', 'LineWidth', 1.8, 'Color', C.orange);
ylim(ax, [-0.5 2.5]); yticks(ax, 0:2);
ylabel(ax, 'cell');
legend(ax, {'pos\_row', 'pos\_col'}, 'Location', 'eastoutside', 'FontSize', 8);
eventLines(ax, EV, true);
styleAx(ax, stopT);

ax = nexttile(tl);
[t, y] = sig('pos_heading');
stairs(ax, t, y, 'LineWidth', 1.8, 'Color', C.purple);
yticks(ax, 0:3); yticklabels(ax, {'N', 'E', 'S', 'W'}); ylim(ax, [-0.5 3.5]);
ylabel(ax, 'pos\_heading');
eventLines(ax, EV, false);
styleAx(ax, stopT);

ax = nexttile(tl); hold(ax, 'on');
[t, um] = sig('ui_msg'); [~, lm] = sig('lcd_msg');
stairs(ax, t, um, 'LineWidth', 1.2, 'Color', [0.65 0.65 0.65]);
stairs(ax, t, lm, 'LineWidth', 2, 'Color', C.green);
yticks(ax, 0:11); yticklabels(ax, msgNames); ylim(ax, [-0.5 11.5]);
ax.TickLabelInterpreter = 'none'; ax.FontSize = 7;
ylabel(ax, 'message');
legend(ax, {'ui\_msg (set at once)', 'lcd\_msg (every 500 ms)'}, 'Location', 'eastoutside', 'FontSize', 8);
xlabel(ax, 'time (s)');
eventLines(ax, EV, false);
styleAx(ax, stopT);
linkaxes(findobj(f3, 'Type', 'axes'), 'x');
figs(end+1) = f3;

% ---------- save ----------
if ~isempty(saveFolder)
    if ~isfolder(saveFolder)
        mkdir(saveFolder);
    end
    names = {'fig1_game_flow.png', 'fig2_actuators.png', 'fig3_position_lcd.png'};
    for k = 1:numel(figs)
        file = fullfile(saveFolder, names{k});
        if exist('exportgraphics', 'file')
            exportgraphics(figs(k), file, 'Resolution', 150);
        else
            saveas(figs(k), file);
        end
        fprintf('  saved %s\n', file);
    end
end
fprintf('Figures ready. Zoom: click the magnifier in a figure''s toolbar; all plots in one figure zoom together.\n');
end

% =====================================================================
function [t, y] = getSig(yout, name)
order = {'ui', 'ui_msg', 'sync', 'rgb', 'buzzer', 'motor_cmd', 'motor_l', ...
         'motor_r', 'magnet', 'servo', 'pos_row', 'pos_col', 'pos_heading', ...
         'lcd_msg', 'lcd_ticks'};
idx = find(strcmp(order, name), 1);
ts = yout{idx}.Values;
t = ts.Time;
y = double(squeeze(ts.Data));
end

function ts = baseTs(var)
% The model InitFcn creates the scenario inputs (sc_*) in the base workspace.
ts = [];
try
    if evalin('base', sprintf('exist(''%s'', ''var'')', var))
        ts = evalin('base', var);
    end
catch
end
end

function f = newFig(name)
f = figure('Name', name, 'NumberTitle', 'off', 'Color', 'w', 'Position', [60 60 1300 820]);
% MATLAB Online's dark theme otherwise gives grey text on the white PNG.
try
    theme(f, 'light');
catch
end
end

function styleAx(ax, stopT)
grid(ax, 'on'); box(ax, 'on');
xlim(ax, [0 stopT]);
ax.GridAlpha = 0.12;
end

function eventLines(ax, EV, withText)
hold(ax, 'on');
yl = ylim(ax);
for k = 1:size(EV, 1)
    xline(ax, EV{k, 1}, ':', 'Color', [0.55 0.55 0.55], 'HandleVisibility', 'off');
    if withText
        text(ax, EV{k, 1}, yl(2), [' ' EV{k, 2}], 'Rotation', 90, 'FontSize', 7, ...
            'Color', [0.35 0.35 0.35], 'HorizontalAlignment', 'right', ...
            'VerticalAlignment', 'bottom', 'Clipping', 'on');
    end
end
ylim(ax, yl);
end

function colorStrip(ax, t, y, stopT)
% RGB LED: 1 red, 2 green, 3 blue, 0 off, drawn as coloured bands.
hold(ax, 'on');
cols = {[0.85 0.85 0.85], [0.85 0.15 0.15], [0.15 0.65 0.25], [0.15 0.35 0.85]};
labels = {'off', 'red', 'green', 'blue'};
edges = [1; find(diff(y) ~= 0) + 1; numel(y) + 1];
for k = 1:numel(edges) - 1
    i0 = edges(k);
    t0 = t(i0);
    if edges(k + 1) <= numel(t), t1 = t(edges(k + 1)); else, t1 = stopT; end
    v = y(i0);
    c = cols{min(max(round(v), 0), 3) + 1};
    patch(ax, [t0 t1 t1 t0], [0 0 1 1], c, 'EdgeColor', 'none');
    if t1 - t0 > 0.6
        text(ax, (t0 + t1) / 2, 0.5, labels{min(max(round(v), 0), 3) + 1}, ...
            'HorizontalAlignment', 'center', 'Color', 'w', 'FontWeight', 'bold', 'FontSize', 8);
    end
end
ylim(ax, [0 1]); yticks(ax, []);
end

function loadWithRetry(slx)
for attempt = 1:4
    try
        load_system(slx);
        return;
    catch err
        fprintf(2, '  load attempt %d failed: %s\n', attempt, err.message);
        if attempt == 4
            rethrow(err);
        end
        pause(2);
    end
end
end
