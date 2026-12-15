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
            url: "https://github.com/Provenance-Emu/Core-Mupen64Plus/releases/download/v0.1.3/libmupen64plus.xcframework.zip",
            checksum: "3c389374a32b7c5cce46df2954b9c7ca17de2b4059342ce0bc25b2ad59057c81"
        )
    ]
)
