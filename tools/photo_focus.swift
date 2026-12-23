// Run Vision entirely on the Mac. Input is an oriented, metadata-free preview.
// Output normalized bounds and the distribution of attention on each axis.
import Foundation
import Vision

let png = FileHandle.standardInput.readDataToEndOfFile()
let handler = VNImageRequestHandler(data: png, options: [:])
let faces = VNDetectFaceRectanglesRequest()
let attention = VNGenerateAttentionBasedSaliencyImageRequest()

// Run separately so that a missing saliency model can't discard face results.
if (try? handler.perform([faces])) != nil {
    print("faces-ready")
    for face in faces.results ?? [] where face.confidence >= 0.5 {
        let box = face.boundingBox
        print("face", box.minX, 1 - box.maxY, box.width, box.height)
    }
}
if (try? handler.perform([attention])) != nil {
    print("attention-ready")
    if let map = attention.results?.first?.pixelBuffer,
       CVPixelBufferGetPixelFormatType(map) == kCVPixelFormatType_OneComponent32Float,
       CVPixelBufferLockBaseAddress(map, .readOnly) == kCVReturnSuccess {
        defer { CVPixelBufferUnlockBaseAddress(map, .readOnly) }
        if let base = CVPixelBufferGetBaseAddress(map) {
            let width = CVPixelBufferGetWidth(map)
            let height = CVPixelBufferGetHeight(map)
            var columns = [Float](repeating: 0, count: width)
            var rows = [Float](repeating: 0, count: height)
            for y in 0..<height {
                let row = base.advanced(by: y * CVPixelBufferGetBytesPerRow(map))
                              .assumingMemoryBound(to: Float.self)
                for x in 0..<width {
                    let weight = row[x] * row[x]
                    rows[y] += weight
                    columns[x] += weight
                }
            }
            print("rows", rows.map { String($0) }.joined(separator: " "))
            print("columns", columns.map { String($0) }.joined(separator: " "))
        }
    }
}
