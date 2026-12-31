#!/usr/bin/env ruby
require 'fileutils'
require 'xcodeproj'

project_path = 'ios/App/App.xcodeproj'
project = Xcodeproj::Project.open(project_path)
app_target = project.targets.find { |t| t.name == 'App' }
raise 'App target not found' unless app_target

ext_name = 'VelvetWidgetExtension'
ext_dir = File.join('ios/App', ext_name)
FileUtils.mkdir_p(ext_dir)

# Copy SwiftUI widget source
FileUtils.cp('VelvetWidget.swift', File.join(ext_dir, 'VelvetWidget.swift'))

# Write Widget Extension Info.plist
info_plist = <<~PLIST
  <?xml version="1.0" encoding="UTF-8"?>
  <!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
  <plist version="1.0">
  <dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>$(DEVELOPMENT_LANGUAGE)</string>
    <key>CFBundleDisplayName</key>
    <string>Velvet Link 小组件</string>
    <key>CFBundleExecutable</key>
    <string>$(EXECUTABLE_NAME)</string>
    <key>CFBundleIdentifier</key>
    <string>$(PRODUCT_BUNDLE_IDENTIFIER)</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>$(PRODUCT_NAME)</string>
    <key>CFBundlePackageType</key>
    <string>$(PRODUCT_BUNDLE_PACKAGE_TYPE)</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>CFBundleVersion</key>
    <string>1</string>
    <key>NSExtension</key>
    <dict>
      <key>NSExtensionPointIdentifier</key>
      <string>com.apple.widgetkit-extension</string>
    </dict>
  </dict>
  </plist>
PLIST
File.write(File.join(ext_dir, 'Info.plist'), info_plist)

# Write shared App Group entitlements for both App and Widget Extension
entitlements = <<~ENT
  <?xml version="1.0" encoding="UTF-8"?>
  <!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
  <plist version="1.0">
  <dict>
    <key>com.apple.security.application-groups</key>
    <array>
      <string>group.xyz.velvetstudio.link</string>
    </array>
  </dict>
  </plist>
ENT
File.write('ios/App/App/App.entitlements', entitlements)
File.write(File.join(ext_dir, "#{ext_name}.entitlements"), entitlements)

# Attach entitlements to main App target
app_target.build_configurations.each do |cfg|
  cfg.build_settings['CODE_SIGN_ENTITLEMENTS'] = 'App/App.entitlements'
end

# Create Widget Extension target
ext_target = project.new_target(:app_extension, ext_name, :ios, '15.0')
ext_group = project.main_group.new_group(ext_name, ext_name)
swift_ref = ext_group.new_reference('VelvetWidget.swift')
ext_group.new_reference('Info.plist')
ext_group.new_reference("#{ext_name}.entitlements")
ext_target.source_build_phase.add_file_reference(swift_ref)

ext_target.build_configurations.each do |cfg|
  s = cfg.build_settings
  s['PRODUCT_BUNDLE_IDENTIFIER'] = 'xyz.velvetstudio.link.VelvetWidget'
  s['PRODUCT_NAME'] = ext_name
  s['INFOPLIST_FILE'] = "#{ext_name}/Info.plist"
  s['CODE_SIGN_ENTITLEMENTS'] = "#{ext_name}/#{ext_name}.entitlements"
  s['SWIFT_VERSION'] = '5.0'
  s['TARGETED_DEVICE_FAMILY'] = '1,2'
  s['IPHONEOS_DEPLOYMENT_TARGET'] = '15.0'
  s['SKIP_INSTALL'] = 'YES'
  s['GENERATE_INFOPLIST_FILE'] = 'NO'
  s['CURRENT_PROJECT_VERSION'] = '1'
  s['MARKETING_VERSION'] = '1.0'
  s['LD_RUNPATH_SEARCH_PATHS'] = ['$(inherited)', '@executable_path/Frameworks', '@executable_path/../../Frameworks']
end

# Link WidgetKit & SwiftUI
['WidgetKit', 'SwiftUI'].each do |fw|
  ref = project.frameworks_group.new_file("System/Library/Frameworks/#{fw}.framework")
  ref.source_tree = 'SDKROOT'
  ext_target.frameworks_build_phase.add_file_reference(ref, true)
end

# Embed .appex into main App target
app_target.add_dependency(ext_target)
embed_phase = app_target.new_copy_files_build_phase('Embed App Extensions')
embed_phase.dst_subfolder_spec = '13'
embed_phase.dst_path = ''
build_file = embed_phase.add_file_reference(ext_target.product_reference)
build_file.settings = { 'ATTRIBUTES' => ['RemoveHeadersOnCopy'] }

project.save
puts "Added iOS WidgetKit extension target #{ext_name} successfully"
