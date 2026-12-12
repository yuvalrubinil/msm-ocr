# For React Native on iOS. CocoaPods wants it here, next to package.json.
require "json"
package = JSON.parse(File.read(File.join(__dir__, "package.json")))

# The C++, built on a Mac by src/sdk/ios/build-core.sh. The npm package has it.
core = "src/sdk/ios/MathOcrCore.xcframework"
raise "#{core} is missing. Run src/sdk/ios/build-core.sh on a Mac" unless File.exist?(File.join(__dir__, core))

Pod::Spec.new do |s|
  s.name = package["name"]
  s.version = package["version"]
  s.summary = package["description"]
  s.homepage = package["homepage"]
  s.license = package["license"]
  s.author = package["author"]
  s.source = { :git => package["repository"]["url"].sub(/^git\+/, ""), :tag => "v#{s.version}" }
  s.module_name = "MathOcr"
  s.platform = :ios, "15.1"
  s.swift_version = "5.0"
  s.source_files = "src/sdk/ios/Sources/MathOcr/*.swift", "src/sdk/react-native/ios/*.{swift,mm}"
  s.vendored_frameworks = core
  install_modules_dependencies(s)
end
