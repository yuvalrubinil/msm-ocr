import MathOcr
import SwiftUI

/// Opens the scanner, and shows what it returned.
@main
struct ExampleApp: App {
    @State private var scanning = false
    @State private var exercises: [ScannedExercise] = []

    var body: some Scene {
        WindowGroup {
            VStack(alignment: .leading, spacing: 16) {
                Text("Exercises").font(.system(size: 34, weight: .bold))
                ScrollView {
                    VStack(spacing: 12) {
                        ForEach(Array(exercises.enumerated()), id: \.offset) { _, exercise in
                            MathExercise(exercise.latex, size: 34)
                                .padding(14)
                                .frame(height: 140)
                                .background(RoundedRectangle(cornerRadius: 26).fill(Color(.secondarySystemGroupedBackground)))
                        }
                    }
                }
                Button { scanning = true } label: {
                    Text("Scan").font(.headline).frame(maxWidth: .infinity).padding(.vertical, 8)
                }
                .buttonStyle(.borderedProminent)
            }
            .padding(20)
            .background(Color(.systemGroupedBackground).ignoresSafeArea())
            .fullScreenCover(isPresented: $scanning) {
                MathScanner { exercises = $0 }
            }
        }
    }
}
