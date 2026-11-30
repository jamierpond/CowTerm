#!/usr/bin/env swift
// Writes the icon macOS draws for an app, as the Dock and Finder show it
// (including any plate the system adds), to a PNG.
//
//   scripts/render-mac-app-icon.swift <app bundle> <output png> [pixels]
import AppKit

let defaultPixels = 256
let arguments = CommandLine.arguments
guard arguments.count >= 3 else {
    FileHandle.standardError.write("usage: render-mac-app-icon.swift <app bundle> <output png> [pixels]\n".data(using: .utf8)!)
    exit(64)
}
let appPath = arguments[1]
let outputPath = arguments[2]
let pixels = arguments.count > 3 ? Int(arguments[3]) ?? defaultPixels : defaultPixels

let icon = NSWorkspace.shared.icon(forFile: appPath)
let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: pixels, pixelsHigh: pixels,
                              bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                              colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
bitmap.size = NSSize(width: pixels, height: pixels)
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
icon.draw(in: NSRect(x: 0, y: 0, width: pixels, height: pixels))
NSGraphicsContext.restoreGraphicsState()
try bitmap.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: outputPath))
print(outputPath)
