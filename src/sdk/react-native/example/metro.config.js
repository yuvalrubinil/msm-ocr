const path = require('path');
const { getDefaultConfig, mergeConfig } = require('@react-native/metro-config');

// The SDK is in this repo. Watch only its TypeScript: the rest of the repo is large.
const sdk = path.resolve(__dirname, '../ts');

module.exports = mergeConfig(getDefaultConfig(__dirname), {
  watchFolders: [sdk],
  resolver: {
    nodeModulesPaths: [path.join(__dirname, 'node_modules')],
    resolveRequest: (context, name, platform) =>
      name === 'msm-ocr'
        ? { type: 'sourceFile', filePath: path.join(sdk, 'index.ts') }
        : context.resolveRequest(context, name, platform),
  },
});
