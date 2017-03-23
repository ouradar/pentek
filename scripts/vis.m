% A convenient script to quick see the recorded I/Q data from the Pentek
% digital transceiver
%

clear variables

% fid = fopen('/Volumes/anastasia/root/trx/test.bin', 'r');
!scp -p root@marina:/root/trx/test.bin ~/Downloads/
fid = fopen('~/Downloads/test.bin', 'r');

% fid = fopen('test.bin', 'r');
np = fread(fid, 1, 'uint32');                    % Number of DMA buffers, usually 16
ng = fread(fid, 1, 'uint32');
r = fread(fid, inf, 'int16=>single');
fclose(fid);

d = r(1:2:end) + 1i * r(2:2:end);

% Number of samples per receive channel
nc = numel(d) / 3;
ns = nc / np;

rx1 = reshape(d(1:nc), [ns, np]);
rx2 = reshape(d(nc+1:2*nc), [ns np]);
rx3 = reshape(d(2*nc+1:3*nc), [ns np]);
rx1_abs = abs(rx1);
rx2_abs = abs(rx2);
rx3_abs = abs(rx3);

%% Find a good threshold
ii = find(rx3_abs(:, 1) > 500, 1);
jj = find(rx3_abs(:, 1) > 500, 1, 'last');
th_even = mean(abs(rx3_abs(ii:jj, 1))) * 0.25;
th_odd = mean(abs(rx3_abs(ii:jj, 2))) * 0.25;
fprintf('even @ %.0f   odd @ %.0f\n', th_even, th_odd);

% Find the edge
ks = zeros(np, 2);
for k = 1: 2 : np
    ii = find(rx3_abs(:, k) > th_even, 1);
    jj = find(rx3_abs(:, k) > th_even, 1, 'last');
    if ~isempty(ii) && ~isempty(jj)
        ks(k, 1) = ii;
        ks(k, 2) = jj;
    end
    
    ii = find(rx3_abs(:, k + 1) > th_odd, 1);
    jj = find(rx3_abs(:, k + 1) > th_odd, 1, 'last');
    if ~isempty(ii) && ~isempty(jj)
        ks(k + 1, 1) = ii;
        ks(k + 1, 2) = jj;
    end
end
fprintf('%d ... %d (%d)\n', [ks, diff(ks, 1, 2)].');

%% Plot
fs = 100e6;
if np <= 8
    clf
    ha = zeros(1, 2 * np);
    for is = np:-1:1
        ha(2 * is) = subplot(np, 2, 2 * is);
        cplot(rx2(:, is))
        xlabel('Sample index')
        ylabel('Raw DAC value')

        ha(2 * is - 1) = subplot(np, 2, 2 * is - 1);
        cplot(rx2(:, is))
        xlabel('Sample index')
        ylabel('Raw DAC value')
    end
    lp = linkprop(ha, {'XLim', 'YLim'});
    title('DDC Samples')
else
    clf
    %down-sampling factor to ease the screen
    ds = 4;
    axes('Unit', 'Normalized', 'Position', [0.04 0.035 0.93 0.94])
    scale = 0.00005;
    t = repmat((0 : ds : ns - 1).' / fs * 1e6, [1, np]);
    offset = repmat((1 : np), [size(t, 1), 1]);
    hm = plot(t, rx3_abs(1 : ds : end, :) * scale + offset, t, -rx3_abs(1 : ds : end, :) * scale + offset);
    hold on
    hraw = plot(t, real(rx3(1 : ds : end, :)) * scale + offset);
    hold off
    cc = get(gca, 'ColorOrder');
    set(gca, 'YDir', 'Reverse', 'YTick', 1 : np)
    for ii = 1 : np
        %c = get(hraw(ii), 'Color');
        ic = rem(floor((ii - 1) / 2), size(cc, 1)) + 1;
        c = cc(ic, :);
        set(hraw(ii), 'Color', c);
        set([hm(ii), hm(ii + np)], 'Color', 0.25 * c + 0.7 * [1 1 1]);
    end
    axis([0, ns / fs * 1e6, 0.5, np + 0.5])
    xlabel('Time (us)')
    ylabel('Pulse #');
    title('First N Pulses')
end
