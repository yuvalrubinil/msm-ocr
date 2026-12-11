// Tells React Native where the native code is.
module.exports = {
  dependency: {
    platforms: {
      android: {
        sourceDir: 'src/sdk/react-native/android',
        packageImportPath: 'import com.mathocr.reactnative.MathOcrPackage;',
        packageInstance: 'new MathOcrPackage()',
      },
      ios: {}, // msm-ocr.podspec
    },
  },
};
