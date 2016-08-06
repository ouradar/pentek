% A convenient script to quick see the recorded I/Q data from the Pentek
% digital transceiver
%

clear variables

% fid = fopen('/Volumes/anastasia/root/trx/test.bin', 'r');
!scp -p root@anastasia:/root/trx/test.bin ~/Downloads/
fid = fopen('~/Downloads/test.bin', 'r');
r = fread(fid, inf, 'int16=>single');
fclose(fid);

d = r(1:2:end) + 1i * r(2:2:end);

% Number of samples per channel
np = 32;
nc = numel(d) / 3;
ns = nc / np;

rx1 = reshape(d(1:nc), [ns, np]);
rx2 = reshape(d(nc+1:nc+nc), [ns np]);
rx1_abs = abs(rx1);

%% Find a good threshold
ii = find(rx1_abs(:, 1) > 500, 1);
jj = find(rx1_abs(:, 1) > 500, 1, 'last');
th_even = mean(abs(rx1_abs(ii:jj, 1))) * 0.25;
th_odd = mean(abs(rx1_abs(ii:jj, 2))) * 0.25;
fprintf('even @ %.0f   odd @ %.0f\n', th_even, th_odd);

% Find the edge
ks = zeros(np, 2);
for k = 1: 2 : np
    ii = find(rx1_abs(:, k) > th_even, 1);
    jj = find(rx1_abs(:, k) > th_even, 1, 'last');
    if ~isempty(ii) && ~isempty(jj)
        ks(k, 1) = ii;
        ks(k, 2) = jj;
    end
    
    ii = find(rx1_abs(:, k + 1) > th_odd, 1);
    jj = find(rx1_abs(:, k + 1) > th_odd, 1, 'last');
    if ~isempty(ii) && ~isempty(jj)
        ks(k + 1, 1) = ii;
        ks(k + 1, 2) = jj;
    end
end
fprintf('%d ... %d (%d)\n', [ks, diff(ks, 1, 2)].');

%% Plot
if np <= 8
    clf
    ha = zeros(1, 2 * np);
    for is = np:-1:1
        ha(2 * is) = subplot(np, 2, 2 * is);
        cplot(rx2(:, is))
        xlabel('Sample index')
        ylabel('Raw DAC value')

        ha(2 * is - 1) = subplot(np, 2, 2 * is - 1);
        cplot(rx1(:, is))
        xlabel('Sample index')
        ylabel('Raw DAC value')
    end
    lp = linkprop(ha, {'XLim', 'YLim'});
    title('DDC Samples')
else
    clf
    axes('Unit', 'Normalized', 'Position', [0.05 0.03 0.9 0.94])
    %scale = 0.40 / max(rx1_abs(:));
    scale = 0.0001;
    hm = plot(rx1_abs * scale + ones(ns, 1) * (1:np));
    hold on
    hraw = plot(real(rx1) * scale + ones(ns, 1) * (1:np));
    hold off
    set(gca, 'YDir', 'Reverse')
    for ii = 1 : numel(hraw)
        c = get(hraw(ii), 'Color');
        set(hm(ii), 'Color', 0.25 * c + 0.7 * [1 1 1]);
    end
    axis([0, ns + 1, 0, np])
end
