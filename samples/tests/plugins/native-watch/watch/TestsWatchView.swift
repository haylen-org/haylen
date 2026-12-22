import SwiftUI

// The one screen of the watch app: the button that asks the phone and the answer that came back.
struct TestsWatchView: View {
    let link: TestsWatchLink

    var body: some View {
        VStack(spacing: 8) {
            Button("Ask the phone") {
                link.ask()
            }
            Text(link.answer)
                .font(.footnote)
                .multilineTextAlignment(.center)
        }
    }
}
