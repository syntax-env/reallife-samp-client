'use strict';

/**
 * Parses a semantic version string like "2.6.0" or "v2.6.1+42" into [major, minor, patch].
 */
function parseSemver(ver) {
  if (typeof ver !== 'string') return [0, 0, 0];
  const clean = ver.trim().replace(/^v/i, '').split(/[-+]/)[0];
  const parts = clean.split('.').map((n) => {
    const parsed = parseInt(n, 10);
    return Number.isFinite(parsed) && parsed >= 0 ? parsed : 0;
  });
  return [parts[0] || 0, parts[1] || 0, parts[2] || 0];
}

/**
 * Compares two semver strings:
 *   -1 if a < b
 *    0 if a == b
 *    1 if a > b
 */
function compareSemver(a, b) {
  const pa = parseSemver(a);
  const pb = parseSemver(b);
  for (let i = 0; i < 3; i++) {
    if (pa[i] < pb[i]) return -1;
    if (pa[i] > pb[i]) return 1;
  }
  return 0;
}

module.exports = { parseSemver, compareSemver };
