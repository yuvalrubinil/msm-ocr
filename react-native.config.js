const fs = require('fs');
const path = require('path');

// Without this, which only a Mac can build, iOS apps are left alone.
const ios = fs.existsSync(path.join(__dirname, 'src/sdk/ios/MathOcrCore.xcframework'));

// Tells React Native where the native code is.
module.exports = {
  dependency: {
    platforms: {
      android: {
        sourceDir: 'src/sdk/react-native/android',
        packageImportPath: 'import com.mathocr.reactnative.MathOcrPackage;',
        packageInstance: 'new MathOcrPackage()',
      },
      ios: ios ? {} : null, // msm-ocr.podspec
    },
  },
};
