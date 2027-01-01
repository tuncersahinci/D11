import UIKit

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {}

final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
    var window: UIWindow?
    private let session = Session()
    private lazy var screen = SynthController(session)

    func scene(_ scene: UIScene, willConnectTo _: UISceneSession, options _: UIScene.ConnectionOptions) {
        guard let scene = scene as? UIWindowScene else { return }
        let window = UIWindow(windowScene: scene)
        window.rootViewController = screen
        window.makeKeyAndVisible()
        self.window = window
    }

    func sceneWillEnterForeground(_: UIScene) {
        session.enter()
        screen.synth.run(true)
    }

    func sceneDidBecomeActive(_: UIScene) {
        Synth.play()      // an interruption doesn't always tell when it is over
    }

    func sceneWillResignActive(_: UIScene) { screen.synth.releaseAll() }

    func sceneDidEnterBackground(_: UIScene) {
        screen.synth.run(false)
        session.leave()
    }
}

final class SynthController: UIViewController {
    let synth: SynthView
    private let session: Session

    init(_ session: Session) {
        self.session = session
        synth = SynthView(session)
        super.init(nibName: nil, bundle: nil)
        synth.openSettings = { [weak self] in self?.showSettings() }
        synth.messageTapped = { [weak self] in self?.share(from: $0) }
    }

    required init?(coder: NSCoder) { fatalError("made in code") }

    override func loadView() { view = synth }
    override var prefersStatusBarHidden: Bool { true }
    override var preferredScreenEdgesDeferringSystemGestures: UIRectEdge { .all }

    private func showSettings() {
        guard presentedViewController == nil else { return }
        let sheet = UINavigationController(rootViewController: SettingsScreen(session))
        sheet.modalPresentationStyle = .formSheet
        sheet.overrideUserInterfaceStyle = .dark
        sheet.view.tintColor = UIColor(red: 1, green: 0.76, blue: 0.29, alpha: 1)
        synth.releaseAll()
        present(sheet, animated: true)
    }

    private func share(from place: CGRect) {
        guard let take = session.last, presentedViewController == nil else { return }
        let sheet = UIActivityViewController(activityItems: [take], applicationActivities: nil)
        sheet.popoverPresentationController?.sourceView = synth
        sheet.popoverPresentationController?.sourceRect = place
        synth.releaseAll()
        present(sheet, animated: true)
    }
}
