"""Unbound fixed conditional/dev compiler-only receipt carrier. Source only."""
import base64, hashlib, json, math, os, re, resource, shutil, signal, stat, subprocess, sys, zlib
from pathlib import Path
MIB=1024**2
HOLD=78
UNKNOWN=79
EXPECTED_PARENT="UNBOUND_CONDITIONAL_DEV_FUTURE_PARENT"
MODE_ROWS={
    "legacy":("conditional",3,13,"linux-native-off",1400),
    "block":("conditional",14,11,"linux-native-off",4200),
    "clean-dev":("dev",1,4,"linux-dev-standalone-object-r0",1000),
    "compat-read":("dev",1,9,"linux-dev-standalone-object-r0",1000),
    "compat-migrate":("dev",1,9,"linux-dev-standalone-object-r0",1000),
}
ACTOR_PINS={'conditional': [69111, '40eb6b793bc793c6f93a31fe4abd034f93fb72be7f1f77755a52e91049958394', 'c99049e786f449eb7de778bb00387bdb3446f479', 'c7f6aebdde082a6e9b197e20d1e2ea54bfadc245821b11eedaa51c18970a91e2'], 'dev': [66555, 'c39c38cb76ece81a153a548b3fe5f9d56ab270b8fd1df43d13e9340d166c3114', '5c28df48ce67a3bbb38ec3eeb800567331bf9669', '6e09ca452029cab5c0206900ecd9391151da577194732a01adf49196e884af87']}
PLAN_PINS={'legacy': [22135, 'b989bc0e303336a0f917a3c6849dbb24c0503a698759de092787ff67f55c7b67', 'aab176dec4b04fcf2998f354c847bedded26e5d3', 'f917dcf466acdba43e81b30a0bc5816a9e0779015e716f787471c6a744e10394'], 'block': [30112, '7d70673b4ad7e4087ab756b2abcd8ab30a340f04287ddd2972aa926440c9c1f2', '0765a2fe086e1f0a99557dd56e25622ae4d67385', 'd37101273df0e1fd717c15cdcec5d990e23f8e8125c7dbaefd877ee43529220b'], 'clean-dev': [10806, 'dcd511e1fe75c8815c3b4e70fd9406febdda93047ac2e1136c991da3122d8353', '5db5fad5c2311d17b01bf8e0319e31e2bc23cd07', '55094efebb2437bc6d850d7babe851bef599adc34f27637f096acfc57147c2d9'], 'compat-read': [14414, '30f462987176c918a86c154e1bf86d574c59719dc1aff5eb5e7b1b529091713e', '0e9a0e57c7147ace13f01c2d6e340b5bf0bfb98c', 'ca319f7f2cc1d78e7c16d324ca7eb56769a9c401bbac044ccea00564092084b6'], 'compat-migrate': [14416, '13c2c441771d7237bb4624e535e61917ec8f68f60e4dd7eedcc1f1ddc4a6a820', '279bb13604a254bd53655e21803f33a2b951eb4a', 'da4845181b2afc23e87c5548b3c943bf3051fce044488ac9cf1da616fdf334c7']}
PART_LENGTHS={'ACTOR_CONDITIONAL': [13360, 13364], 'ACTOR_DEV': [12904, 12904], 'PLAN_LEGACY': [10032], 'PLAN_BLOCK': [11416], 'PLAN_CLEAN_DEV': [6628], 'PLAN_COMPAT_READ': [7848], 'PLAN_COMPAT_MIGRATE': [7852]}
DIAGNOSTICS={'conditional': (('entry', 'hosted', 'plan', 'event', 'roots-capacity', 'producer', 'validator', 'config', 'git-parent-tree', 'git-parent-row', 'git-scope', 'stock', 'inventory', 'source-stock', 'variant-prepare', 'compile', 'compile-retire', 'object-deps', 'export', 'export-retire', 'export-parse', 'final-rejoin', 'receipt', 'configure', 'configure-retire', 'compile-db', 'compile-db-rejoin'), ('Hold', 'Refusal', 'OSError', 'ValueError', 'TypeError', 'KeyError', 'IndexError', 'JSONDecodeError', 'FileNotFoundError', 'PermissionError', 'TimeoutExpired', 'Other'), ('actor-invocation', 'actual-dependency-duplicate', 'actual-dependency-outside-lexical', 'actual-dependency-outside-roles', 'actual-dependency-roster', 'actual-dependency-tu-missing', 'artifact-roster', 'canonical-report-cap', 'capacity', 'capture-after-child', 'capture-before', 'capture-close', 'capture-joint-rejoin', 'capture-mark', 'capture-repeat', 'capture-terminal', 'carrier-delta', 'checkout-identity', 'child-nonzero', 'child-stderr', 'class', 'classes', 'cmake-configure-roster', 'cmake-configure-source', 'cmake-coverage-object', 'cmake-db-argv', 'cmake-db-extent', 'cmake-db-fields', 'cmake-db-flags', 'cmake-db-identity', 'cmake-db-includes', 'cmake-db-output', 'cmake-db-roster', 'cmake-db-threads', 'cmake-default-all', 'cmake-generated-dep-absolute', 'cmake-image', 'cmake-role-closure', 'cmake-version', 'commit-bind', 'compile-stdout', 'compiler', 'compiler-id', 'conditional-current-commit', 'conditional-current-scope', 'conditional-dep-roles', 'conditional-dep-target', 'conditional-dep-tu', 'conditional-dep-wire', 'conditional-event', 'conditional-export-custody', 'conditional-export-roster', 'conditional-export-zero', 'conditional-generated-rejoin', 'conditional-plan', 'conditional-plan-config', 'conditional-plan-path', 'conditional-plan-roles', 'conditional-plan-scope', 'conditional-plan-sources', 'conditional-plan-variants', 'conditional-report-alias', 'conditional-report-source', 'conditional-report-wire', 'conditional-source-lines', 'conditional-source-pin', 'conditional-source-roster', 'conditional-stock-config', 'config-canonical', 'config-git-role', 'config-pin', 'config-post', 'config-role', 'config-schema', 'configuration', 'coverage-exclusion-marker', 'coverage-flag-roster', 'coverage-route', 'ctest-command-directory', 'ctest-count', 'ctest-roster', 'ctest-schema', 'current-head', 'db-argv', 'db-cap', 'db-compiler', 'db-duplicate', 'db-fields', 'db-flags', 'db-foreign-selected', 'db-includes', 'db-json', 'db-missing', 'db-mode', 'db-roots', 'db-roster', 'db-source', 'db-threads', 'deadline', 'default-input-alias', 'default-input-wire', 'definition', 'dependency-closure-rejoin', 'dependency-diagnostic-count', 'dependency-diagnostic-grammar', 'dependency-diagnostic-role', 'direct-arguments', 'direct-case-duplicate', 'direct-dep-empty', 'direct-dep-role', 'direct-dep-root', 'direct-dep-spelling', 'direct-duplicate-target', 'direct-empty', 'direct-enabled-single-target', 'direct-flags', 'direct-link', 'direct-macro', 'direct-main-dep', 'direct-name', 'direct-platform', 'direct-source-role', 'direct-sources', 'direct-targets', 'directory-owner', 'directory-path', 'directory-prefix', 'directory-rejoin', 'directory-shape', 'directory-type', 'disabled-registered-test', 'disk-after-child', 'disk-before-child', 'disk-gate', 'duplicate-class', 'duplicate-geometry', 'duplicate-json', 'duplicate-json-key', 'duplicate-key', 'duplicate-native-denominator', 'duplicate-object', 'duplicate-record-key', 'duplicate-target', 'elf-build-id-changed', 'elf-build-id-count', 'elf-build-id-shape', 'elf-build-id-value', 'empty-object', 'enabled-lanes-empty', 'event', 'event-bind', 'event-parent', 'export-custody', 'export-diagnostic', 'export-records', 'file-api-index', 'file-body', 'file-cap', 'file-change', 'file-changed', 'file-close', 'file-extra', 'file-mark', 'file-open-identity', 'file-path', 'file-rejoin', 'file-shape', 'file-short', 'file-type', 'fresh-disk', 'fresh-output', 'fresh-work', 'function-fields', 'function-hit-summary', 'function-keyset', 'function-summary', 'generated-rejoin', 'generated-shape', 'git-attrs-eol', 'git-attrs-roster', 'git-attrs-text', 'git-attrs-wire', 'git-commit', 'git-commit-address', 'git-committed-universe', 'git-crlf-shape', 'git-format', 'git-index-stage', 'git-owner', 'git-root', 'git-roster', 'git-singleton-parent', 'git-vector', 'graph-post', 'group-accounted-bytes', 'group-artifact-changed', 'group-artifact-shape', 'group-binary-object', 'group-build-id', 'group-compiler', 'group-default-graph', 'group-directory-roster', 'group-document-path', 'group-document-post', 'group-elf-build-id-roster', 'group-elf-build-id-size', 'group-elf-extent', 'group-elf-header', 'group-elf-note', 'group-elf-note-extent', 'group-elf-note-header', 'group-elf-note-roster', 'group-elf-program-table', 'group-elf-range', 'group-elf-short', 'group-empty-map-pair', 'group-export-arguments', 'group-file-build-id', 'group-file-change', 'group-file-extent', 'group-file-extra', 'group-file-identity', 'group-file-pin', 'group-file-short', 'group-graph-artifact', 'group-graph-role', 'group-graph-roster', 'group-graph-state', 'group-id-duplicate', 'group-inventory-attrs', 'group-inventory-count', 'group-inventory-maintained-roster', 'group-inventory-partition', 'group-inventory-path', 'group-inventory-row', 'group-inventory-scope', 'group-line-union-cap', 'group-native-count-shape', 'group-native-git-pin', 'group-native-lcov-roster', 'group-native-lcov-summary', 'group-native-maintained-roster', 'group-native-maintained-uncompiled', 'group-native-notcovered', 'group-native-partition-identity', 'group-native-partition-reparse', 'group-native-partition-roster', 'group-native-percent', 'group-native-root', 'group-native-source-alias', 'group-native-source-authority', 'group-native-source-class', 'group-native-source-unbound', 'group-native-summary-count', 'group-native-summary-pair', 'group-native-summary-pair-roster', 'group-native-summary-pin', 'group-native-summary-roster', 'group-native-summary-schema', 'group-native-summary-wire', 'group-native-test-content', 'group-native-totals', 'group-object-content', 'group-object-kind', 'group-object-partition', 'group-object-roster', 'group-opaque-role', 'group-pin4', 'group-pin4-extent', 'group-platform', 'group-private-path', 'group-producer-pin', 'group-producer-role', 'group-producer-roster', 'group-producer-scope', 'group-producer-state', 'group-profile-diagnostic', 'group-profile-geometry', 'group-profile-id', 'group-profile-missing', 'group-profile-mode', 'group-profile-native-denominator', 'group-profile-order', 'group-profile-pid', 'group-profile-platform', 'group-profile-roster', 'group-profile-totals', 'group-receipt-cap', 'group-report-pin', 'group-role-alias', 'group-role-change', 'group-role-duplicate', 'group-role-post', 'group-roots', 'group-roster', 'group-schema', 'group-source-content', 'group-source-native', 'group-tracked-universe', 'group-universe-alias', 'group-universe-class', 'group-universe-counts', 'group-universe-roster', 'group-universe-row', 'head', 'head-native-width', 'helper-pin', 'helper-rejoin', 'hosted', 'hosted-required', 'include-dir', 'instrumented-empty', 'integer-range', 'integer-spelling', 'json-duplicate', 'json-nonfinite', 'junit-fail', 'junit-incomplete', 'junit-roster', 'junit-status', 'junit-unexpected-skip', 'junit-unsafe', 'known-child', 'label', 'lane', 'lane-missing', 'lane-not-admitted', 'lane-platform', 'lcov-alias-collision', 'lcov-lines', 'lcov-unbound-source', 'line-zero', 'list', 'list-order-or-duplicate', 'live-group', 'llvm-pair-order', 'llvm-pair-shape', 'llvm-pair-state', 'llvm-profile-count', 'maintained', 'maintained-compiled-empty', 'matrix-options', 'mem-shape', 'merge-diagnostic', 'metadata-command', 'missing-instrumentation', 'model-root', 'native-lanes', 'native-options', 'native-summary-range', 'nested-record', 'ninja-deps-count', 'ninja-deps-header', 'ninja-deps-nondefault', 'ninja-deps-row', 'ninja-version', 'no-executed-lines', 'nonzero-baseline', 'object-changed', 'object-elf', 'object-post', 'object-profile-byte-cap', 'object-profile-cap', 'object-shape', 'object-short-read', 'objects', 'output-content', 'output-exists', 'output-paths', 'output-short', 'parent-tree', 'path', 'path-alias', 'path-components', 'path-identity', 'path-syntax', 'plan-pin', 'producer-canonical', 'producer-cap', 'producer-merged-profile-count', 'producer-profile-bytes', 'producer-profile-count', 'producer-profile-identity', 'producer-report-identity', 'producer-scope', 'producer-scope-hash', 'producer-state', 'producer-test-count', 'producer-toolchain', 'profile-byte-cap', 'profile-count', 'profile-geometry', 'profile-id-missing', 'profile-id-name', 'profile-id-roster', 'profile-id-wire', 'profile-inputs', 'profile-name', 'profile-native-denominator', 'profile-object-alias', 'profile-post', 'profile-probe-diagnostic', 'profile-probe-map', 'profile-runtime', 'profile-source-roster', 'python-lane', 'receipt-before', 'receipt-cap', 'receipt-close', 'receipt-verify', 'receipt-write', 'record-fields', 'repo', 'report-birth', 'report-close', 'report-extent', 'report-parent', 'report-rejoin', 'report-row', 'report-shape', 'report-tag', 'report-write', 'response-argument', 'role-content', 'root-overlap', 'roots', 'roster', 'row-outside-record', 'run-attempt', 'run-bind', 'schema', 'schema-fields', 'schema-keys', 'scope-canonical', 'scope-cap', 'scope-index', 'scope-pathspec', 'scope-tree', 'sha256', 'singleton-parent', 'source-canonical', 'source-cap', 'source-class', 'source-close', 'source-dir', 'source-empty', 'source-held', 'source-line-extent', 'source-mode', 'source-name', 'source-partition', 'source-post', 'source-rejoin', 'source-repeat', 'source-roster-cap', 'source-shape', 'sources', 'stage', 'stock-body', 'stock-body-mark', 'stock-body-path', 'stock-body-read', 'stock-body-repeat', 'stock-body-shape', 'stock-closure-children', 'stock-closure-profile', 'stock-closure-roles', 'stock-closure-rows', 'stock-closure-version', 'stock-mark', 'stock-owner-alias', 'stock-owner-directory', 'stock-owner-file', 'stock-owner-path', 'stock-owner-role', 'stock-preflight', 'stock-tool-missing', 'stock-tool-shape', 'stock-version', 'stock-version-capture', 'stock-version-child', 'string-list', 'summary-fields', 'summary-mismatch', 'target-kind', 'target-type', 'test-partition', 'text', 'tool', 'tool-name', 'tracked-role', 'tracked-source-byte-mismatch', 'unapproved-source', 'unclassified', 'unclassified-code', 'unclosed-or-empty-report', 'vector-argv', 'vector-entry', 'vector-flags', 'vector-includes', 'vector-role', 'vector-threads', 'version', 'write-readback', 'zero-profile')), 'dev': (('entry', 'hosted', 'plan', 'event', 'roots-capacity', 'producer', 'validator', 'config', 'git-parent-tree', 'git-parent-row', 'git-scope', 'stock', 'inventory', 'source-stock', 'variant-prepare', 'compile', 'compile-retire', 'object-deps', 'export', 'export-retire', 'export-parse', 'final-rejoin', 'receipt', 'configure', 'configure-retire', 'compile-db', 'compile-db-rejoin'), ('Hold', 'Refusal', 'OSError', 'ValueError', 'TypeError', 'KeyError', 'IndexError', 'JSONDecodeError', 'FileNotFoundError', 'PermissionError', 'TimeoutExpired', 'Other'), ('actor-invocation', 'actual-dependency-duplicate', 'actual-dependency-outside-lexical', 'actual-dependency-outside-roles', 'actual-dependency-roster', 'actual-dependency-tu-missing', 'artifact-roster', 'canonical-report-cap', 'capacity', 'capture-after-child', 'capture-before', 'capture-close', 'capture-joint-rejoin', 'capture-mark', 'capture-repeat', 'capture-terminal', 'carrier-delta', 'checkout-identity', 'child-nonzero', 'child-stderr', 'class', 'classes', 'cmake-configure-roster', 'cmake-configure-source', 'cmake-coverage-object', 'cmake-db-argv', 'cmake-db-extent', 'cmake-db-fields', 'cmake-db-flags', 'cmake-db-identity', 'cmake-db-includes', 'cmake-db-output', 'cmake-db-roster', 'cmake-db-threads', 'cmake-default-all', 'cmake-generated-dep-absolute', 'cmake-image', 'cmake-role-closure', 'cmake-version', 'commit-bind', 'compile-stdout', 'compiler', 'compiler-id', 'conditional-current-commit', 'conditional-current-scope', 'conditional-dep-roles', 'conditional-dep-target', 'conditional-dep-tu', 'conditional-dep-wire', 'conditional-event', 'conditional-export-custody', 'conditional-export-roster', 'conditional-export-zero', 'conditional-generated-rejoin', 'conditional-plan', 'conditional-plan-config', 'conditional-plan-path', 'conditional-plan-roles', 'conditional-plan-scope', 'conditional-plan-sources', 'conditional-plan-variants', 'conditional-report-alias', 'conditional-report-source', 'conditional-report-wire', 'conditional-source-lines', 'conditional-source-pin', 'conditional-source-roster', 'conditional-stock-config', 'config-canonical', 'config-git-role', 'config-pin', 'config-post', 'config-role', 'config-schema', 'configuration', 'coverage-exclusion-marker', 'coverage-flag-roster', 'coverage-route', 'ctest-command-directory', 'ctest-count', 'ctest-roster', 'ctest-schema', 'current-head', 'db-argv', 'db-cap', 'db-compiler', 'db-duplicate', 'db-external-source', 'db-fields', 'db-flags', 'db-foreign-selected', 'db-includes', 'db-json', 'db-missing', 'db-mode', 'db-output', 'db-output-cap', 'db-roots', 'db-roster', 'db-source', 'db-threads', 'deadline', 'default-input-alias', 'default-input-wire', 'definition', 'dependency-closure-rejoin', 'dependency-diagnostic-count', 'dependency-diagnostic-grammar', 'dependency-diagnostic-role', 'dev-configure-definitions', 'dev-configure-profile', 'direct-arguments', 'direct-case-duplicate', 'direct-dep-empty', 'direct-dep-role', 'direct-dep-root', 'direct-dep-spelling', 'direct-duplicate-target', 'direct-empty', 'direct-enabled-single-target', 'direct-flags', 'direct-link', 'direct-macro', 'direct-main-dep', 'direct-name', 'direct-platform', 'direct-source-role', 'direct-sources', 'direct-targets', 'directory-owner', 'directory-path', 'directory-prefix', 'directory-rejoin', 'directory-shape', 'directory-type', 'disabled-registered-test', 'disk-after-child', 'disk-before-child', 'disk-gate', 'duplicate-class', 'duplicate-geometry', 'duplicate-json', 'duplicate-json-key', 'duplicate-key', 'duplicate-native-denominator', 'duplicate-object', 'duplicate-record-key', 'duplicate-target', 'elf-build-id-changed', 'elf-build-id-count', 'elf-build-id-shape', 'elf-build-id-value', 'empty-object', 'enabled-lanes-empty', 'event', 'event-bind', 'event-parent', 'export-custody', 'export-diagnostic', 'export-records', 'file-api-index', 'file-body', 'file-cap', 'file-change', 'file-changed', 'file-close', 'file-extra', 'file-mark', 'file-open-identity', 'file-path', 'file-rejoin', 'file-shape', 'file-short', 'file-type', 'fresh-disk', 'fresh-output', 'fresh-work', 'function-fields', 'function-hit-summary', 'function-keyset', 'function-summary', 'generated-rejoin', 'generated-shape', 'git-attrs-eol', 'git-attrs-roster', 'git-attrs-text', 'git-attrs-wire', 'git-commit', 'git-commit-address', 'git-committed-universe', 'git-crlf-shape', 'git-format', 'git-index-stage', 'git-owner', 'git-root', 'git-roster', 'git-singleton-parent', 'git-vector', 'graph-post', 'group-accounted-bytes', 'group-artifact-changed', 'group-artifact-shape', 'group-binary-object', 'group-build-id', 'group-compiler', 'group-default-graph', 'group-directory-roster', 'group-document-path', 'group-document-post', 'group-elf-build-id-roster', 'group-elf-build-id-size', 'group-elf-extent', 'group-elf-header', 'group-elf-note', 'group-elf-note-extent', 'group-elf-note-header', 'group-elf-note-roster', 'group-elf-program-table', 'group-elf-range', 'group-elf-short', 'group-empty-map-pair', 'group-export-arguments', 'group-file-build-id', 'group-file-change', 'group-file-extent', 'group-file-extra', 'group-file-identity', 'group-file-pin', 'group-file-short', 'group-graph-artifact', 'group-graph-role', 'group-graph-roster', 'group-graph-state', 'group-id-duplicate', 'group-inventory-attrs', 'group-inventory-count', 'group-inventory-maintained-roster', 'group-inventory-partition', 'group-inventory-path', 'group-inventory-row', 'group-inventory-scope', 'group-line-union-cap', 'group-native-count-shape', 'group-native-git-pin', 'group-native-lcov-roster', 'group-native-lcov-summary', 'group-native-maintained-roster', 'group-native-maintained-uncompiled', 'group-native-notcovered', 'group-native-partition-identity', 'group-native-partition-reparse', 'group-native-partition-roster', 'group-native-percent', 'group-native-root', 'group-native-source-alias', 'group-native-source-authority', 'group-native-source-class', 'group-native-source-unbound', 'group-native-summary-count', 'group-native-summary-pair', 'group-native-summary-pair-roster', 'group-native-summary-pin', 'group-native-summary-roster', 'group-native-summary-schema', 'group-native-summary-wire', 'group-native-test-content', 'group-native-totals', 'group-object-content', 'group-object-kind', 'group-object-partition', 'group-object-roster', 'group-opaque-role', 'group-pin4', 'group-pin4-extent', 'group-platform', 'group-private-path', 'group-producer-pin', 'group-producer-role', 'group-producer-roster', 'group-producer-scope', 'group-producer-state', 'group-profile-diagnostic', 'group-profile-geometry', 'group-profile-id', 'group-profile-missing', 'group-profile-mode', 'group-profile-native-denominator', 'group-profile-order', 'group-profile-pid', 'group-profile-platform', 'group-profile-roster', 'group-profile-totals', 'group-receipt-cap', 'group-report-pin', 'group-role-alias', 'group-role-change', 'group-role-duplicate', 'group-role-post', 'group-roots', 'group-roster', 'group-schema', 'group-source-content', 'group-source-native', 'group-tracked-universe', 'group-universe-alias', 'group-universe-class', 'group-universe-counts', 'group-universe-roster', 'group-universe-row', 'head', 'head-native-width', 'helper-pin', 'helper-rejoin', 'hosted', 'hosted-required', 'include-dir', 'instrumented-empty', 'integer-range', 'integer-spelling', 'json-duplicate', 'json-nonfinite', 'junit-fail', 'junit-incomplete', 'junit-roster', 'junit-status', 'junit-unexpected-skip', 'junit-unsafe', 'known-child', 'label', 'lane', 'lane-missing', 'lane-not-admitted', 'lane-platform', 'lcov-alias-collision', 'lcov-lines', 'lcov-unbound-source', 'line-zero', 'list', 'list-order-or-duplicate', 'live-group', 'llvm-pair-order', 'llvm-pair-shape', 'llvm-pair-state', 'llvm-profile-count', 'maintained', 'maintained-compiled-empty', 'matrix-options', 'mem-shape', 'merge-diagnostic', 'metadata-command', 'missing-instrumentation', 'model-root', 'native-lanes', 'native-options', 'native-summary-range', 'nested-record', 'ninja-deps-count', 'ninja-deps-header', 'ninja-deps-nondefault', 'ninja-deps-row', 'ninja-version', 'no-executed-lines', 'nonzero-baseline', 'object-changed', 'object-elf', 'object-post', 'object-profile-byte-cap', 'object-profile-cap', 'object-shape', 'object-short-read', 'objects', 'output-content', 'output-exists', 'output-paths', 'output-short', 'parent-tree', 'path', 'path-alias', 'path-components', 'path-identity', 'path-syntax', 'plan-pin', 'producer-canonical', 'producer-cap', 'producer-merged-profile-count', 'producer-profile-bytes', 'producer-profile-count', 'producer-profile-identity', 'producer-report-identity', 'producer-scope', 'producer-scope-hash', 'producer-state', 'producer-test-count', 'producer-toolchain', 'profile-byte-cap', 'profile-count', 'profile-geometry', 'profile-id-missing', 'profile-id-name', 'profile-id-roster', 'profile-id-wire', 'profile-inputs', 'profile-name', 'profile-native-denominator', 'profile-object-alias', 'profile-post', 'profile-probe-diagnostic', 'profile-probe-map', 'profile-runtime', 'profile-source-roster', 'python-lane', 'receipt-before', 'receipt-cap', 'receipt-close', 'receipt-verify', 'receipt-write', 'record-fields', 'repo', 'report-birth', 'report-close', 'report-extent', 'report-parent', 'report-rejoin', 'report-row', 'report-shape', 'report-tag', 'report-write', 'response-argument', 'role-content', 'root-overlap', 'roots', 'roster', 'row-outside-record', 'run-attempt', 'run-bind', 'schema', 'schema-fields', 'schema-keys', 'scope-canonical', 'scope-cap', 'scope-index', 'scope-pathspec', 'scope-tree', 'sha256', 'singleton-parent', 'source-canonical', 'source-cap', 'source-class', 'source-close', 'source-dir', 'source-empty', 'source-held', 'source-line-extent', 'source-mode', 'source-name', 'source-partition', 'source-post', 'source-rejoin', 'source-repeat', 'source-roster-cap', 'source-shape', 'sources', 'stage', 'stock-body', 'stock-body-mark', 'stock-body-path', 'stock-body-read', 'stock-body-repeat', 'stock-body-shape', 'stock-closure-children', 'stock-closure-profile', 'stock-closure-roles', 'stock-closure-rows', 'stock-closure-version', 'stock-mark', 'stock-owner-alias', 'stock-owner-directory', 'stock-owner-file', 'stock-owner-path', 'stock-owner-role', 'stock-preflight', 'stock-tool-missing', 'stock-tool-shape', 'stock-version', 'stock-version-capture', 'stock-version-child', 'string-list', 'summary-fields', 'summary-mismatch', 'target-kind', 'target-type', 'test-partition', 'text', 'tool', 'tool-name', 'tracked-role', 'tracked-source-byte-mismatch', 'unapproved-source', 'unclassified', 'unclassified-code', 'unclosed-or-empty-report', 'vector-argv', 'vector-entry', 'vector-fields', 'vector-flags', 'vector-includes', 'vector-rejoin', 'vector-role', 'vector-threads', 'version', 'write-readback', 'zero-profile'))}
STOCK_ORDER=("cc","cxx","cov","profdata","clang","cmake","ctest","ninja")
active=False
def need(ok):
    if not ok: raise ValueError("fixed-conditional-dev-carrier")
def pin(b):
    frame=b"blob "+str(len(b)).encode("ascii")+b"\0"+b
    return [len(b),hashlib.sha256(b).hexdigest(),
            hashlib.sha1(frame,usedforsecurity=False).hexdigest(),hashlib.sha256(frame).hexdigest()]
def wire(v):
    return json.dumps(v,ensure_ascii=True,sort_keys=True,separators=(",",":"),allow_nan=False).encode("ascii")+b"\n"
def load(raw):
    def pairs(items):
        out={}
        for k,v in items:
            need(k not in out);out[k]=v
        return out
    def invalid(_):
        raise ValueError("nonfinite")
    return json.loads(raw,object_pairs_hook=pairs,parse_constant=invalid)
def shape_pin(p,cap=64*MIB):
    return (type(p) is list and len(p)==4 and type(p[0]) is int and 0<=p[0]<=cap
        and all(type(x) is str and re.fullmatch(r"[a-f0-9]{"+str(n)+r"}",x) is not None
                for x,n in zip(p[1:],(64,40,64),strict=True)))
def mode_plan(raw,mode):
    need(type(mode) is str and mode in MODE_ROWS and type(raw) is bytes and 0<len(raw)<=MIB)
    need(pin(raw)==PLAN_PINS[mode]);p=load(raw);need(wire(p)==raw)
    kind,count,maint,profile,_=MODE_ROWS[mode]
    need(type(p) is dict and p["schema"]==("flitz-FS-original-root-CMake-conditional-object-zero-plan-v2" if kind=="conditional" else "flitz-FS-original-dev-standalone-object-zero-plan-v1") and p["mode"]==mode and p["repo"]=="strmt7/FlitzFS" and p["reviewHead"]==EXPECTED_PARENT
        and type(p["reviewTree"]) is str and re.fullmatch(r"[a-f0-9]{40}",p["reviewTree"]) is not None
        and p["stockProfile"]==profile and p["scopeRows"]=={"legacy":48,"block":53,"clean-dev":31,"compat-read":37,"compat-migrate":37}[mode]
        and type(p["variants"]) is list and len(p["variants"])==count
        and sum(v["class"]=="maintained" for v in p["roles"].values())==maint)
    ids=[v["target"] for v in p["variants"]]
    need(len(set(ids))==count and all(type(t) is str and re.fullmatch(r"[a-z0-9_]+",t) is not None for t in ids))
    if kind=="conditional":need(all(type(v.get("threads")) is bool and v["threads"] is (mode=="block") for v in p["variants"]))
    else:need(all("threads" not in v for v in p["variants"]))
    return p
def inflate(values,expect,key):
    need(type(values) is list and all(type(v) is str and v.isascii() for v in values))
    need([len(v) for v in values]==PART_LENGTHS[key] and all(0<len(v)<=18000 for v in values) and sum(map(len,values))<=36000)
    packed=base64.b64decode("".join(values),validate=True)
    obj=zlib.decompressobj();raw=obj.decompress(packed,expect[0]+1)
    need(len(raw)==expect[0] and obj.eof and obj.unused_data==obj.unconsumed_tail==b"" and pin(raw)==expect)
    return raw
def abs_path(s):
    return type(s) is str and s.isascii() and 1<len(s)<=4096 and s.startswith("/") and all(
        re.fullmatch(r"[A-Za-z0-9._+-]+",p) is not None and p not in (".","..") for p in s[1:].split("/"))
def mark(s):
    return (s.st_dev,s.st_ino,s.st_mode,s.st_nlink,s.st_uid,s.st_gid,s.st_size,s.st_ctime_ns,s.st_mtime_ns)
def identity(m):
    return m[:3]+m[4:6]
def chain(path,prior=None,base=None,base_mutable=False):
    need(path.is_absolute() and ".." not in path.parts)
    names=tuple(reversed((path,*path.parents)));observed=[]
    if prior is not None:need(len(prior)<=len(names) and tuple(p for p,_ in prior)==names[:len(prior)])
    for i,p in enumerate(names):
        m=mark(p.lstat());need(stat.S_ISDIR(m[2]) and m[4] in (0,os.geteuid()) and not m[2]&0o022)
        if prior is not None and i<len(prior):
            old=prior[i][1]
            need(identity(m)==identity(old) if base_mutable and p==base else m==old)
        observed.append((p,m))
    return tuple(observed)
def base_owner(base,prior,mutable=False):
    observed=chain(base,prior,base,mutable)
    m=observed[-1][1];need(m[4]==os.geteuid() and not m[2]&0o022)
    return observed
def owned_dir(path,base,prior,expected=None,mutable=False):
    observed=chain(path,prior,base,True)
    m=observed[-1][1];need(m[4]==os.geteuid() and stat.S_IMODE(m[2])==0o700)
    if expected is not None:need(identity(m)==identity(expected) if mutable else m==expected)
    return observed
def named(path,parents):
    chain(path.parent,parents)
    return mark(path.lstat())
def safe_read(path,fd,expected,parents,cap):
    need(expected[6]<=cap and expected==mark(os.fstat(fd))==named(path,parents))
    body=os.pread(fd,expected[6]+1,0)
    need(len(body)==expected[6] and os.pread(fd,expected[6]+1,0)==body and not os.pread(fd,1,expected[6])
        and expected==mark(os.fstat(fd))==named(path,parents))
    return body
def held_read(path,parents,cap):
    m=named(path,parents);need(stat.S_ISREG(m[2]) and m[3]==1 and m[4]==os.geteuid() and not m[2]&0o022 and 0<m[6]<=cap)
    fd=None
    try:
        fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC)
        raw=safe_read(path,fd,m,parents,cap)
        close=fd;fd=None;os.close(close);need(named(path,parents)==m)
    except BaseException:
        if fd is not None:
            close=fd;fd=None
            try:os.close(close)
            except BaseException:pass
        raise SystemExit(UNKNOWN) from None
    return raw
def capacity(root):
    m=[x for x in Path("/proc/meminfo").read_text().splitlines() if x.startswith("MemAvailable:")]
    need(len(m)==1 and re.fullmatch(r"MemAvailable:\s+[0-9]+ kB",m[0]) is not None)
    need(int(m[0].split()[1])>=4*1024*1024 and shutil.disk_usage(root).free>=8*1024*MIB and os.getloadavg()[0]<=8)
def create(path,body,base,prior,stage_mark):
    # This operation changes only the private owner directory's metadata.
    owned_dir(path.parent,base,prior,stage_mark,True)
    fd=os.open(path,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW|os.O_CLOEXEC,0o400)
    parents=owned_dir(path.parent,base,prior,stage_mark,True)
    old=mark(os.fstat(fd));need(old==named(path,parents) and stat.S_ISREG(old[2])
        and stat.S_IMODE(old[2])==0o400 and old[3]==1 and old[4]==os.geteuid() and old[6]==0)
    if body is not None:
        need(os.write(fd,body)==len(body));os.fsync(fd)
        m=mark(os.fstat(fd));need(m[:6]==old[:6] and safe_read(path,fd,m,parents,MIB)==body)
    else:m=old
    return path,fd,m,body
def child_run(argv,cwd,env,sources,captures,base,prior,stage_mark,seconds):
    proc=None;terminal=False;rc=None
    try:
        parents=owned_dir(sources[0][0].parent,base,prior,stage_mark)
        for p,fd,m,b in sources:need(safe_read(p,fd,m,parents,MIB)==b)
        for p,fd,m,_ in captures:need(m[6]==0 and m==mark(os.fstat(fd))==named(p,parents))
        capacity(base)
        proc=subprocess.Popen(argv,cwd=cwd,env=env,stdin=subprocess.DEVNULL,
            stdout=captures[0][1],stderr=captures[1][1],close_fds=True,start_new_session=True)
        rc=proc.wait(timeout=seconds);terminal=True
    except BaseException:
        if proc is not None and not terminal:
            try:
                if proc.poll() is None and os.getpgid(proc.pid)==proc.pid:
                    os.killpg(proc.pid,signal.SIGTERM);proc.wait(timeout=5)
            except BaseException:pass
        raise SystemExit(UNKNOWN) from None
    # In a known wait result, never re-poll or signal. Group absence only
    # describes this direct group, not separately sessioned descendants.
    need(type(rc) is int and rc in (0,HOLD))
    try:os.killpg(proc.pid,0)
    except ProcessLookupError:pass
    else:raise SystemExit(UNKNOWN)
    parents=owned_dir(sources[0][0].parent,base,prior,stage_mark)
    terminal_marks=[]
    for p,fd,m,_ in captures:
        t=mark(os.fstat(fd));need(t[:6]==m[:6] and t==named(p,parents) and 0<=t[6]<=2*MIB)
        terminal_marks.append(t)
    need(terminal_marks[0][:2]!=terminal_marks[1][:2])
    result=[safe_read(p,fd,t,parents,2*MIB) for (p,fd,_,_),t in zip(captures,terminal_marks,strict=True)]
    for p,fd,m,b in sources:need(safe_read(p,fd,m,parents,MIB)==b)
    for (p,fd,_,_),t in zip(captures,terminal_marks,strict=True):need(t==mark(os.fstat(fd))==named(p,parents))
    for (p,fd,_,_),t in zip(captures,terminal_marks,strict=True):
        os.close(fd);need(named(p,parents)==t)
    for p,fd,m,b in reversed(sources):
        os.close(fd);need(named(p,parents)==m)
    owned_dir(sources[0][0].parent,base,prior,stage_mark)
    return rc,result[0],result[1]
def stock_versions(image):
    need(image in ("20261214.36.1","20261220.41.1"))
    cmake={"20261214.36.1":"4.5.1","20261220.41.1":"4.5.2"}[image]
    return dict(zip(STOCK_ORDER,("22.1.2",)*5+(cmake,cmake,"1.13.2"),strict=True))
def stock_closure(doc,profile,image):
    want=stock_versions(image)
    need(type(doc) is dict and set(doc)=={"schema","imageLabel","toolchainProfile","roles","preflightComplete","finalFullRejoin","sourceRejoin","knownChildrenClosed"}
        and doc["schema"]=="flitz-hosted-native-stock-closure-v1" and doc["imageLabel"]==image
        and doc["toolchainProfile"]==profile and all(doc[k] is True for k in ("preflightComplete","finalFullRejoin","sourceRejoin","knownChildrenClosed"))
        and type(doc["roles"]) is list and len(doc["roles"])==8)
    seen={}
    for role,row in zip(sorted(want),doc["roles"],strict=True):
        need(type(row) is dict and set(row)=={"role","version","binaryBytes","binarySHA256"} and row["role"]==role and row["version"]==want[role]
            and type(row["binaryBytes"]) is int and 0<row["binaryBytes"]<=2*1024*MIB
            and type(row["binarySHA256"]) is str and re.fullmatch(r"[a-f0-9]{64}",row["binarySHA256"]) and row["binarySHA256"]!="0"*64)
        seen[role]=(row["binaryBytes"],row["binarySHA256"])
    need(seen["cc"]==seen["clang"])
def known_child(v):
    need(type(v) is dict and set(v)=={"naturalRC","groupClosed","stdout","stderr","capacityBefore"}
        and type(v["naturalRC"]) is int and v["naturalRC"]==0 and v["groupClosed"] is True
        and shape_pin(v["stdout"]) and v["stderr"]==pin(b""))
    c=v["capacityBefore"]
    need(type(c) is dict and set(c)=={"disk","memKiB","load"} and type(c["disk"]) is int and c["disk"]>=2*1024*MIB
        and type(c["memKiB"]) is int and c["memKiB"]>=4*1024*1024
        and type(c["load"]) is float and math.isfinite(c["load"]) and 0<=c["load"]<=8)
def unique_lines(ls,cap):
    need(type(ls) is list and all(type(x) is int and 0<x<=cap for x in ls) and ls==sorted(set(ls)))
    return ls
def receipt_summary(raw,plan,mode,head,parent,runid,image):
    kind,count,maint,profile,_=MODE_ROWS[mode]
    need(type(raw) is bytes and 0<len(raw)<=16*MIB)
    doc=load(raw);need(wire(doc)==raw and type(doc) is dict)
    schema="flitz-FS-conditional-original-CMake-object-zero-actual-v2" if kind=="conditional" else "flitz-FS-original-dev-standalone-CMake-object-zero-actual-v1"
    common={"schema","repo","head","parent","tree","runID","runAttempt","mode","stockClosure","configureProfile","configureDefinitions",
        "scopeTreePin4","scopeIndexPin4","sourceReviewHead","configure","compileDatabasePin4","compileDatabaseRows","objects",
        "maintained","mappedFiles","mappedLines","objectOnly","noFirstPartyTargetLink","cmakeInternalProbeCompileLinkPossible",
        "noRuntime","noProviderUpload","noFabricatedZero","optionalPython3FindDisabled"}
    conditional={"ordinaryConfigureEquivalent"}
    dev={"ordinaryRootConfigureEquivalent","originalStandaloneConfigurePreserved","compatNativeBuildTestsForcedOff","configuredSourceRoot"}
    need(set(doc)==common|(conditional if kind=="conditional" else dev))
    need(doc["schema"]==schema and doc["repo"]=="strmt7/FlitzFS" and doc["head"]==head and doc["parent"]==parent
        and type(doc["tree"]) is str and re.fullmatch(r"[a-f0-9]{40}",doc["tree"]) and doc["tree"]!="0"*40
        and doc["runID"]==runid and type(doc["runAttempt"]) is int and doc["runAttempt"]==1 and doc["mode"]==mode
        and doc["scopeTreePin4"]==plan["scopeTreePin4"] and doc["scopeIndexPin4"]==plan["scopeIndexPin4"]
        and doc["sourceReviewHead"]==plan["reviewHead"] and doc["sourceReviewHead"]==parent
        and doc["configureProfile"]==plan["configureProfile"] and doc["configureDefinitions"]==plan["configureDefinitions"]
        and all(doc[k] is True for k in ("objectOnly","noFirstPartyTargetLink","cmakeInternalProbeCompileLinkPossible","noRuntime","noProviderUpload","noFabricatedZero")))
    if kind=="conditional":
        need(doc["ordinaryConfigureEquivalent"] is False and doc["optionalPython3FindDisabled"] is True)
    else:
        need(doc["ordinaryRootConfigureEquivalent"] is False and doc["originalStandaloneConfigurePreserved"] is True
            and doc["compatNativeBuildTestsForcedOff"] is (mode!="clean-dev") and doc["optionalPython3FindDisabled"] is False
            and doc["configuredSourceRoot"]==("clean_product" if mode=="clean-dev" else "tools/dev/compatibility"))
    stock_closure(doc["stockClosure"],profile,image);known_child(doc["configure"])
    need(shape_pin(doc["compileDatabasePin4"],32*MIB) and type(doc["compileDatabaseRows"]) is int and count<=doc["compileDatabaseRows"]<=10000)
    roles=plan["roles"];expected=sorted(p for p,v in roles.items() if v["class"]=="maintained");need(len(expected)==maint)
    union={p:set() for p in expected};deps=set();scalar=[]
    need(type(doc["objects"]) is list and len(doc["objects"])==count)
    for v,row in zip(plan["variants"],doc["objects"],strict=True):
        need(type(row) is dict and set(row)=={"id","tu","actualArgvPin4","flagsPin4","includesPin4","threadsFlag","objectPin4",
            "dependencyPin4","actualDependencies","compile","export","exportState","rawRecordCount","recordPaths","mappedMaintained","branchFunctionIdentity"})
        # Threads::Threads in the target permits, but does not require, an emitted -pthread.
        # The actual child proves exact CMake flags and preserves argv; dev/legacy cannot add it.
        need(row["id"]==v["target"] and row["tu"]==v["tu"] and type(row["threadsFlag"]) is bool
            and (not row["threadsFlag"] or kind=="conditional" and v["threads"] is True)
            and row["branchFunctionIdentity"]=="VARIANT_ONLY_NOT_MERGED_OR_UPLOADED")
        for key in ("actualArgvPin4","flagsPin4","includesPin4","objectPin4","dependencyPin4"):need(shape_pin(row[key]) and row[key][0]>0)
        known_child(row["compile"]);known_child(row["export"]);need(row["compile"]["stdout"]==pin(b""))
        closure=row["actualDependencies"];records=row["recordPaths"];mapped=row["mappedMaintained"]
        need(type(closure) is list and len(closure)==len(set(closure)) and v["tu"] in closure and set(closure)<=set(v["lexical"])<=set(roles)
            and type(records) is list and records==sorted(set(records)) and set(records)<=set(closure)
            and type(row["rawRecordCount"]) is int and len(records)<=row["rawRecordCount"]<=10000 and type(mapped) is list)
        if row["exportState"]=="NO_COMPILER_SOURCE_RECORDS":
            need(not records and not mapped and row["rawRecordCount"]==0 and row["export"]["stdout"]==pin(b""))
        else:need(row["exportState"]=="COMPILER_SOURCE_RECORDS" and bool(records) and row["rawRecordCount"]>0)
        need([m["path"] for m in mapped]==sorted(set(records)&set(expected)))
        for m in mapped:
            path=m["path"];need(set(m)=={"path","lines"})
            union[path].update(unique_lines(m["lines"],roles[path]["lineCap"]))
        deps.update(closure);scalar.append((v["target"],len(closure),len(mapped)))
    need(type(doc["maintained"]) is list and [x["path"] for x in doc["maintained"]]==expected)
    for row in doc["maintained"]:
        p=row["path"];lines=unique_lines(row["lines"],roles[p]["lineCap"]);want="MAPPED_ZERO_BASELINE" if union[p] else "COMPILED_NO_EXECUTABLE_MAPPING_OBSERVED" if p in deps else "UNRESOLVED"
        need(set(row)=={"path","lines","state"} and lines==sorted(union[p]) and row["state"]==want)
    files=sum(bool(v) for v in union.values());total=sum(map(len,union.values()))
    need(type(doc["mappedFiles"]) is int and type(doc["mappedLines"]) is int and doc["mappedFiles"]==files and doc["mappedLines"]==total)
    return files,total,scalar
def marker_prefix(kind):return "FS_CONDITIONAL_OBJECT" if kind=="conditional" else "FS_DEV_OBJECT"
def hold_summary(stdout,mode):
    kind=MODE_ROWS[mode][0];prefix=marker_prefix(kind);phases,categories,reasons=DIAGNOSTICS[kind]
    lines=stdout.splitlines()
    if not stdout.endswith(b"\n") or not lines:return None
    try:last=lines[-1].decode("ascii")
    except UnicodeError:return None
    m=re.fullmatch(prefix+r"_HOLD phase=([a-z0-9-]+) category=([A-Za-z]+) reason=([a-z0-9-]+)",last)
    if m is None or m[1] not in phases or m[2] not in categories or m[3] not in reasons:return None
    return (m[1],m[2],m[3])
def pass_lines(mode,summary,receipt_sha,image):
    kind,count,maint,_,_=MODE_ROWS[mode];files,total,scalars=summary;prefix=marker_prefix(kind);versions=stock_versions(image)
    rows=[f"COVERAGE_STOCK role={role} state=PASS observed={versions[role]}" for role in STOCK_ORDER]
    rows.extend(f"{prefix}_ZERO id={name} dependencies={deps} mapped={mapped} targetLink=NO runtime=NO" for name,deps,mapped in scalars)
    rows.append(f"{prefix}_ZERO PASS mode={mode} configure=1 objects={count} maintained={maint} mapped={files} lines={total} hits=0 targetLink=NO runtime=NO provider=NO receipt={receipt_sha}")
    return ("\n".join(rows)+"\n").encode("ascii")
def event_authority(env):
    need(re.fullmatch(r"[a-f0-9]{40}",EXPECTED_PARENT) and EXPECTED_PARENT!="0"*40)
    need(sys.version_info[:3]==(3,14,4) and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode and sys.flags.optimize==0)
    need(env.get("CI")==env.get("GITHUB_ACTIONS")=="true" and env.get("RUNNER_ENVIRONMENT")=="github-hosted"
        and env.get("RUNNER_OS")=="Linux" and env.get("RUNNER_ARCH")=="X64"
        and env.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and env.get("GITHUB_REPOSITORY_ID")=="1449269445"
        and env.get("GITHUB_REPOSITORY_OWNER_ID")=="28989754" and env.get("GITHUB_REF")=="refs/heads/main"
        and env.get("GITHUB_EVENT_NAME")=="push" and env.get("GITHUB_RUN_ATTEMPT")=="1"
        and env.get("GITHUB_ACTOR")==env.get("GITHUB_TRIGGERING_ACTOR")=="strmt7"
        and env.get("GITHUB_JOB")=="baseline" and env.get("FLITZ_PUBLIC")=="public"
        and env.get("FLITZ_PUSH_BEFORE")==EXPECTED_PARENT and env.get("FLITZ_PUSH_FORCED")=="false")
    head=env.get("GITHUB_SHA","");runid=env.get("GITHUB_RUN_ID","");mode=env.get("FLITZ_CONDITIONAL_MODE","")
    need(type(mode) is str and mode in MODE_ROWS and re.fullmatch(r"[a-f0-9]{40}",head) and head not in (EXPECTED_PARENT,"0"*40)
        and env.get("GITHUB_WORKFLOW_SHA")==env.get("FLITZ_PUSH_AFTER")==head and re.fullmatch(r"[1-9][0-9]{0,19}",runid)
        and re.fullmatch(r"github_[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}",env.get("RUNNER_TRACKING_ID","")))
    image=env.get("ImageVersion");stock_versions(image)
    need(not any(k in env for k in ("GH_TOKEN","GITHUB_TOKEN","CC_TOKEN","CODECOV_TOKEN","ACTIONS_ID_TOKEN_REQUEST_TOKEN","ACTIONS_ID_TOKEN_REQUEST_URL")))
    root=env.get("GITHUB_WORKSPACE");tmp=env.get("RUNNER_TEMP")
    need(abs_path(root) and abs_path(tmp) and root!=tmp and not root.startswith(tmp+"/") and not tmp.startswith(root+"/"))
    root=Path(root);tmp=Path(tmp)
    need(root.name==root.parent.name=="FlitzFS" and tmp.name=="_temp" and tmp.parent==root.parent.parent)
    return root,tmp,head,runid,mode,image
def main():
    global active
    env=os.environ
    root,base,head,runid,mode,image=event_authority(env)
    kind,count,maint,profile,seconds=MODE_ROWS[mode]
    prior=base_owner(base,chain(base));root_chain=chain(root)
    event_path=base/"_github_workflow"/"event.json";need(env.get("GITHUB_EVENT_PATH")==str(event_path))
    parents=chain(event_path.parent,prior)
    ev=load(held_read(event_path,parents,16*MIB))
    need(ev["before"]==EXPECTED_PARENT and ev["after"]==head and ev["ref"]=="refs/heads/main" and ev["forced"] is False
        and ev["repository"]["private"] is False and ev["repository"]["full_name"]=="strmt7/FlitzFS"
        and type(ev["repository"]["id"]) is int and ev["repository"]["id"]==1449269445
        and type(ev["repository"]["owner"]["id"]) is int and ev["repository"]["owner"]["id"]==28989754 and ev["sender"]["login"]=="strmt7" and type(ev["sender"]["id"]) is int and ev["sender"]["id"]==28989754)
    akey="ACTOR_"+kind.upper();pkey="PLAN_"+mode.upper().replace("-","_")
    actor=inflate([env.get("FLITZ_"+akey+"_0"),env.get("FLITZ_"+akey+"_1")],ACTOR_PINS[kind],akey)
    raw=inflate([env.get("FLITZ_"+pkey)],PLAN_PINS[mode],pkey);plan=mode_plan(raw,mode)
    stem="flitz-conditional-original" if kind=="conditional" else "flitz-original-dev"
    capacity(base);base_owner(base,prior)
    stage=base/(stem+"-intake-"+mode+"-"+runid);work=base/(stem+"-"+mode+"-"+runid)
    for p in (stage,work):
        try:p.lstat()
        except FileNotFoundError:pass
        else:raise ValueError("fresh-stage")
    active=True
    stage.mkdir(mode=0o700);m=owned_dir(stage,base,prior)[-1][1]
    sources=(create(stage/"actor.py",actor,base,prior,m),create(stage/"public-plan.json",raw,base,prior,m))
    captures=(create(stage/"stdout",None,base,prior,m),create(stage/"stderr",None,base,prior,m))
    marks=[x[2][:2] for x in (*sources,*captures)];need(len(set(marks))==4)
    current=owned_dir(stage,base,prior,m,True)[-1][1];chain(root,root_chain)
    child_env={k:env[k] for k in ("CI","GITHUB_ACTIONS","RUNNER_ENVIRONMENT","RUNNER_OS","RUNNER_ARCH","GITHUB_REPOSITORY",
        "GITHUB_EVENT_NAME","GITHUB_RUN_ATTEMPT","GITHUB_REF","GITHUB_SHA","GITHUB_WORKFLOW_SHA","GITHUB_WORKSPACE","RUNNER_TEMP",
        "GITHUB_RUN_ID","GITHUB_JOB","FLITZ_PUBLIC","FLITZ_PUSH_BEFORE","FLITZ_PUSH_AFTER","FLITZ_PUSH_FORCED","RUNNER_TRACKING_ID","ImageVersion")}
    child_env.update({"PATH":"/usr/local/bin:/usr/bin:/bin","HOME":str(stage),"TMPDIR":str(stage),"LANG":"C.UTF-8","LC_ALL":"C.UTF-8","DEBUGINFOD_URLS":""})
    resource.setrlimit(resource.RLIMIT_CORE,(0,0));resource.setrlimit(resource.RLIMIT_FSIZE,(128*MIB,128*MIB))
    rc,out,err=child_run(["/usr/bin/python3","-I","-S","-B",str(sources[0][0]),str(sources[1][0]),pin(raw)[1]],
        root,child_env,sources,captures,base,prior,current,seconds)
    chain(root,root_chain);base_owner(base,prior,True)
    if rc==HOLD:
        typed=hold_summary(out,mode)
        if typed is not None:print(marker_prefix(kind)+"_HOLD phase="+typed[0]+" category="+typed[1]+" reason="+typed[2],flush=True)
        print("FS_CONDITIONAL_DEV_CARRIER_KNOWN_HOLD mode="+mode+" raw_output=NO successor=NO",flush=True);return HOLD
    need(err==b"")
    wp=owned_dir(work,base,prior)
    receipt=held_read(work/"baseline-receipt.json",wp,16*MIB)
    summary=receipt_summary(receipt,plan,mode,head,EXPECTED_PARENT,runid,image);digest=pin(receipt)[1]
    expected=pass_lines(mode,summary,digest,image);need(out==expected)
    owned_dir(stage,base,prior,current);owned_dir(work,base,prior,wp[-1][1]);chain(root,root_chain)
    for line in expected.decode("ascii").splitlines():print(line,flush=True)
    print("FS_CONDITIONAL_DEV_CARRIER PASS mode="+mode+" captureClosed=YES sourceClosed=YES artifact=receipt-only",flush=True)
    return 0
def entry():
    try:return main()
    except BaseException as exc:
        # A closed preflight refusal is HOLD, but an explicitly unknown held
        # event lifecycle remains sticky even before our private stage birth.
        ambiguous=active or (isinstance(exc,SystemExit) and type(exc.code) is int and exc.code==UNKNOWN)
        if ambiguous:
            phase="owned-stage" if active else "preflight-custody"
            try:print("FS_CONDITIONAL_DEV_CARRIER_UNKNOWN phase="+phase+" successor=NO",flush=True)
            finally:os._exit(UNKNOWN)
        print("FS_CONDITIONAL_DEV_CARRIER_HOLD phase=preflight successor=NO",flush=True);return HOLD
if __name__=="__main__":
    raise SystemExit(entry())
