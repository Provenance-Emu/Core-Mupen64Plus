// swift-tools-version:6.0
import PackageDescription

// Release manifest. Each release's tag points this at that release's archive and
// checksum (on a commit that sits on no branch), so depend on a version tag, not on
// a branch.
let package = Package(
    name: "Core-Mupen64Plus",
    platforms: [.iOS(.v17), .tvOS(.v17), .macOS(.v14), .macCatalyst(.v17), .visionOS(.v1), .watchOS(.v9)],
    products: [.library(name: "libmupen64plus", targets: ["libmupen64plus"])],
    targets: [
        .binaryTarget(
            name: "libmupen64plus",
            url: "https://github.com/Provenance-Emu/Core-Mupen64Plus/releases/download/v0.1.1/libmupen64plus.xcframework.zip",
            checksum: "79dc7e7574098c61a1787806693f16d29ddb13ea0eda7428eebbdc592327b7c5"
        )
    ]
)
