import CarPlay
import MapKit
import os
import UIKit

// The car displays of Haylen Rides on CarPlay: on the car display, a map template over the map that the app draws, with buttons whose images the app renders, the previews of the trips that the app hands over and the guidance of the trip that drives, whose maneuvers and travel estimates come from the Lua route. The navigation bar and the map buttons hide a few seconds after the last touch and come back with a tap, as in the leading navigation apps, so the map fills the display. The Dashboard and the instrument cluster of CarPlay show the map that the app draws there, under the maneuvers that CarPlay shows of the guidance. It keeps what the app sent, so a car display that connects later shows it at once.
@MainActor
final class RidesCarNavigator: NSObject, CPMapTemplateDelegate {
    struct Trip: Decodable {
        let id: Int
        let name: String
        let summary: String
        let details: String
        let distance: Double
        let seconds: Double
        let latitude: Double
        let longitude: Double
    }

    struct Lane: Decodable {
        let angles: [Double]
        let highlighted: Double?
        let preferred: Bool?
    }

    struct Maneuver: Decodable {
        let kind: String
        let instruction: String
        let shortInstruction: String
        let road: String
        let distance: Double
        let seconds: Double
        let lanes: [Lane]?
        let laneInstruction: String?
    }

    struct Trips: Decodable {
        let trips: [Trip]
    }

    struct Guidance: Decodable {
        let trip: Int
        let maneuvers: [Maneuver]
    }

    struct Progress: Decodable {
        let maneuver: Int
        let distance: Double
        let seconds: Double
        let tripDistance: Double
        let tripSeconds: Double
    }

    struct Ending: Decodable {
        let arrived: Bool
    }

    struct Status: Encodable {
        let connected: Bool
    }

    static let shared = RidesCarNavigator()

    private static let guidanceColor = UIColor(red: 0.043, green: 0.133, blue: 0.224, alpha: 1)
    private static let roadColor = UIColor(white: 1, alpha: 0.35)
    private static let junctionSize = CGSize(width: 140, height: 100)
    private static let knobStep: CGFloat = 80
    private static let styles: [String: UIUserInterfaceStyle] = ["light": .light, "dark": .dark]
    // CarPlay shows at most two shortcuts in the Dashboard.
    private static let shortcutCount = 2
    private static let shortcutImage = UIImage(systemName: "arrow.triangle.turn.up.right.diamond.fill")!
    private nonisolated static let logger = Logger(subsystem: "com.haylen.plugins.rides-car", category: "carplay")

    var context: HaylenPluginContext?

    private var interfaceController: CPInterfaceController?
    private var dashboard: CPDashboardController?
    private var dashboardScene: CPTemplateApplicationDashboardScene?
    private var pendingPreview: Int?
    private var maps: [RidesCarMapController.Surface: RidesCarMapController] = [:]
    private var panning = false
    private var panned = CGPoint.zero
    private var mapTemplate: CPMapTemplate?
    private var trips: [Trip] = []
    private var previews: [CPTrip] = []
    private var guidance: Guidance?
    private var progress: Progress?
    private var session: CPNavigationSession?
    private var sessionTrip: CPTrip?
    private var maneuvers: [CPManeuver] = []
    private var laneGuidances: [NSObject?] = []
    private var currentManeuver = -1
    private var buttonImages: [String: UIImage] = [:]

    var status: Status {
        Status(connected: mapTemplate != nil)
    }

    func connect(_ controller: CPInterfaceController, window: CPWindow, style: UIUserInterfaceStyle) {
        showMap(on: .carplay, in: window, style: style)

        let template = CPMapTemplate()
        template.mapDelegate = self
        template.guidanceBackgroundColor = Self.guidanceColor
        template.automaticallyHidesNavigationBar = true
        template.hidesButtonsWithNavigationBar = true
        interfaceController = controller
        mapTemplate = template
        controller.setRootTemplate(template, animated: false, completion: nil)

        if let guidance {
            begin(guidance)
        }
        updateButtons()
        showPendingPreview()
    }

    func disconnect() {
        removeMap(of: .carplay)
        panning = false
        interfaceController = nil
        mapTemplate = nil
        previews = []
        session = nil
        sessionTrip = nil
        maneuvers = []
        laneGuidances = []
        currentManeuver = -1
    }

    // The Dashboard shows the map of the app with the shortcuts to its trips.
    func connectDashboard(_ controller: CPDashboardController, window: UIWindow, scene: CPTemplateApplicationDashboardScene) {
        showMap(on: .dashboard, in: window, style: nil)
        dashboard = controller
        dashboardScene = scene
        updateShortcuts()
    }

    func disconnectDashboard() {
        removeMap(of: .dashboard)
        dashboard = nil
        dashboardScene = nil
    }

    // Shows the map of the app in the window of a scene of CarPlay, with the content style of the scene, or nil for a scene that tells none.
    func showMap(on surface: RidesCarMapController.Surface, in window: UIWindow, style: UIUserInterfaceStyle?) {
        let map = RidesCarMapController(context: context, surface: surface, style: style)
        window.rootViewController = map
        maps[surface] = map
    }

    func removeMap(of surface: RidesCarMapController.Surface) {
        maps[surface]?.remove()
        maps[surface] = nil
    }

    func setContentStyle(_ style: UIUserInterfaceStyle, of surface: RidesCarMapController.Surface) {
        maps[surface]?.style = style
    }

    // A map shows the app while its scene is in the foreground, also while the phone is locked.
    func setShowing(_ value: Bool, of surface: RidesCarMapController.Surface) {
        maps[surface]?.isShowing = value
    }

    // The car zooms the map of its instrument cluster by itself, such as with a control on the wheel.
    func zoomCluster(_ direction: String) {
        context?.emit("clusterZoom", payload: ["direction": direction], options: [])
    }

    // Takes the images of the buttons, a PNG file for each name and style that the app rendered at the scale of the car display, and joins the two styles of each name, so CarPlay picks the one of the day or the night of the car.
    func setButtonImages(_ params: Any) throws(HaylenFailure) {
        guard let values = params as? [String: Any], let scale = values["scale"] as? Double, scale > 0, let list = values["images"] as? [[String: Any]] else {
            throw HaylenFailure("The method \"setButtonImages\" needs a scale and a list of images.", code: "invalidParams")
        }

        var assets: [String: UIImageAsset] = [:]
        for entry in list {
            guard let name = entry["name"] as? String, let styleName = entry["style"] as? String, let style = Self.styles[styleName], let data = entry["png"] as? Data, let image = UIImage(data: data, scale: scale) else {
                throw HaylenFailure("Every image of \"setButtonImages\" needs a name, the style \"light\" or \"dark\" and the bytes of a PNG file.", code: "invalidParams")
            }

            let asset = assets[name] ?? UIImageAsset()
            let traits = UITraitCollection(traitsFrom: [UITraitCollection(userInterfaceStyle: style), UITraitCollection(displayScale: scale)])
            asset.register(image.withRenderingMode(.alwaysOriginal), with: traits)
            assets[name] = asset
        }
        for (name, asset) in assets {
            buttonImages[name] = asset.image(with: UITraitCollection(displayScale: scale))
        }
        updateButtons()
    }

    func setTrips(_ list: [Trip]) {
        trips = list
        if session == nil {
            mapTemplate?.hideTripPreviews()
            previews = []
        }
        updateButtons()
        updateShortcuts()
    }

    func start(_ value: Guidance) throws {
        guard trips.contains(where: { $0.id == value.trip }) else {
            throw HaylenFailure("The trip \(value.trip) is not one of the trips that \"setTrips\" handed over.", code: "invalidParams")
        }
        guard !value.maneuvers.isEmpty else {
            throw HaylenFailure("The guidance of the trip \(value.trip) needs at least one maneuver.", code: "invalidParams")
        }

        guidance = value
        progress = nil
        begin(value)
        updateButtons()
    }

    func update(_ value: Progress) {
        progress = value
        apply(value)
    }

    func end(arrived: Bool) {
        if arrived {
            session?.finishTrip()
        } else {
            session?.cancelTrip()
        }
        clearGuidance()
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, startedTrip trip: CPTrip, using routeChoice: CPRouteChoice) {
        guard let id = trip.userInfo as? Int else {
            return
        }

        mapTemplate.hideTripPreviews()
        previews = []
        updateButtons()
        context?.emit("preview", payload: [:], options: [])
        context?.emit("tripStarted", payload: ["trip": id], options: [])
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, selectedPreviewFor trip: CPTrip, using routeChoice: CPRouteChoice) {
        if let id = trip.userInfo as? Int {
            context?.emit("preview", payload: ["trip": id], options: [])
        }
    }

    func mapTemplateDidCancelNavigation(_ mapTemplate: CPMapTemplate) {
        clearGuidance()
        context?.emit("guidanceEnded", payload: [:], options: [])
    }

    func mapTemplateDidShowPanningInterface(_ mapTemplate: CPMapTemplate) {
        panning = true
        updateButtons()
    }

    func mapTemplateDidDismissPanningInterface(_ mapTemplate: CPMapTemplate) {
        panning = false
        updateButtons()
        context?.emit("recenter", payload: [:], options: [])
    }

    // A pan of the map reaches the app as the scroll of the car display, in the points that the finger moved since the last update.
    func mapTemplateDidBeginPanGesture(_ mapTemplate: CPMapTemplate) {
        panned = .zero
        maps[.carplay]?.postPan(.zero, phase: .began)
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, didUpdatePanGestureWithTranslation translation: CGPoint, velocity: CGPoint) {
        let step = CGPoint(x: translation.x - panned.x, y: translation.y - panned.y)
        panned = translation
        maps[.carplay]?.postPan(step, phase: .changed)
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, didEndPanGestureWithVelocity velocity: CGPoint) {
        maps[.carplay]?.postPan(.zero, phase: .ended)
    }

    // The arrows of the panning interface and the knob move the map by a step, as a short pan does.
    func mapTemplate(_ mapTemplate: CPMapTemplate, panWith direction: CPMapTemplate.PanDirection) {
        var step = CGPoint.zero
        if direction.contains(.left) {
            step.x += Self.knobStep
        }
        if direction.contains(.right) {
            step.x -= Self.knobStep
        }
        if direction.contains(.up) {
            step.y += Self.knobStep
        }
        if direction.contains(.down) {
            step.y -= Self.knobStep
        }
        maps[.carplay]?.postPan(step, phase: .none)
    }

    private func begin(_ value: Guidance) {
        guard let mapTemplate, let trip = trips.first(where: { $0.id == value.trip }) else {
            return
        }

        session?.cancelTrip()
        mapTemplate.hideTripPreviews()
        previews = []

        let route = makeTrip(trip)
        let started = mapTemplate.startNavigationSession(for: route)
        maneuvers = value.maneuvers.map(makeManeuver)
        laneGuidances = value.maneuvers.map { _ in nil }
        if #available(iOS 18.0, *) {
            addLanes(value.maneuvers, to: started)
        }
        session = started
        sessionTrip = route
        show(0)
        if let progress {
            apply(progress)
        }
    }

    private func apply(_ value: Progress) {
        let index = value.maneuver - 1
        guard let session, let sessionTrip, maneuvers.indices.contains(index) else {
            return
        }

        if index != currentManeuver {
            show(index)
        }
        session.updateEstimates(estimates(value.distance, value.seconds), for: maneuvers[index])
        mapTemplate?.updateEstimates(estimates(value.tripDistance, value.tripSeconds), for: sessionTrip)
    }

    private func show(_ index: Int) {
        guard let session else {
            return
        }

        currentManeuver = index
        session.upcomingManeuvers = Array(maneuvers[index...].prefix(2))
        if #available(iOS 18.0, *) {
            session.currentLaneGuidance = laneGuidances[index] as? CPLaneGuidance
        }
    }

    private func clearGuidance() {
        guidance = nil
        progress = nil
        session = nil
        sessionTrip = nil
        maneuvers = []
        laneGuidances = []
        currentManeuver = -1
        updateButtons()
    }

    // The bar holds what the driver does next: the routes, closing their previews, ending the guidance or leaving the panning of the map, and the map holds the zoom and the panning. A button shows once the app handed over its images.
    private func updateButtons() {
        guard let mapTemplate else {
            return
        }

        var leading: [CPBarButton] = []
        var trailing: [CPBarButton] = []
        if panning {
            trailing = barButton("recenter") { [weak self] in self?.mapTemplate?.dismissPanningInterface(animated: true) }
        } else if session != nil {
            trailing = barButton("end") { [weak self] in self?.endByDriver() }
        } else if !previews.isEmpty {
            leading = barButton("close") { [weak self] in self?.hidePreviews() }
        } else if !trips.isEmpty {
            leading = barButton("routes") { [weak self] in self?.showPreviews(selecting: nil) }
        }
        mapTemplate.leadingNavigationBarButtons = leading
        mapTemplate.trailingNavigationBarButtons = trailing
        mapTemplate.mapButtons = mapButton("zoomIn") { [weak self] in self?.context?.emit("zoom", payload: ["direction": "in"], options: []) }
            + mapButton("zoomOut") { [weak self] in self?.context?.emit("zoom", payload: ["direction": "out"], options: []) }
            + mapButton("pan") { [weak self] in self?.mapTemplate?.showPanningInterface(animated: true) }
    }

    private func barButton(_ name: String, action: @escaping @MainActor () -> Void) -> [CPBarButton] {
        guard let image = buttonImages[name] else {
            return []
        }

        return [CPBarButton(image: image) { _ in action() }]
    }

    private func mapButton(_ name: String, action: @escaping @MainActor () -> Void) -> [CPMapButton] {
        guard let image = buttonImages[name] else {
            return []
        }

        let button = CPMapButton { _ in action() }
        button.image = image
        return [button]
    }

    // CarPlay shows the map of the app in its Dashboard only while the app guides a trip or offers shortcuts there, and the icon of the app otherwise, so the Dashboard offers the first trips while no guidance drives, each of which opens the app on the car display with the route of the trip previewed. The process of CarPlay that draws the templates ends on an empty list of shortcuts, so the Dashboard keeps its last shortcuts while the app hands over no trips.
    private func updateShortcuts() {
        guard let dashboard, !trips.isEmpty else {
            return
        }

        dashboard.shortcutButtons = trips.prefix(Self.shortcutCount).map { trip in
            CPDashboardButton(titleVariants: [trip.name], subtitleVariants: [trip.summary], image: Self.shortcutImage) { [weak self] _ in self?.openShortcut(trip.id) }
        }
    }

    // A shortcut runs while CarPlay keeps showing its Dashboard, so it previews its trip and opens the URL of the app from the scene of the Dashboard, which CarPlay answers by bringing the app to the car display. The preview waits for the map template when the car display connects only after the tap.
    private func openShortcut(_ trip: Int) {
        pendingPreview = trip
        showPendingPreview()
        guard let dashboardScene, let scheme = context?.parameters["urlScheme"] as? String else {
            return
        }
        guard let url = URL(string: "\(scheme)://") else {
            Self.logger.error("The parameter \"urlScheme\" of the plugin \"rides-car\" holds \"\(scheme, privacy: .public)\", which is no URL scheme. Give it letters, digits, \"+\", \"-\" and \".\" alone, starting with a letter.")
            return
        }

        dashboardScene.open(url, options: nil) { opened in
            if !opened {
                Self.logger.error("CarPlay did not open the app on the car display for the shortcut of the trip \(trip). The app must declare the URL scheme \"\(scheme, privacy: .public)\" of the parameter \"urlScheme\" of the plugin \"rides-car\".")
            }
        }
    }

    private func showPendingPreview() {
        guard let trip = pendingPreview, mapTemplate != nil else {
            return
        }

        pendingPreview = nil
        if session == nil && trips.contains(where: { $0.id == trip }) {
            showPreviews(selecting: trip)
        }
    }

    // Previews every trip on the car display, with the trip of the id selected, or the first one.
    private func showPreviews(selecting id: Int?) {
        guard let mapTemplate else {
            return
        }

        previews = trips.map(makeTrip)
        let selected = previews.first { $0.userInfo as? Int == id } ?? previews.first
        let configuration = CPTripPreviewTextConfiguration(startButtonTitle: "Go", additionalRoutesButtonTitle: nil, overviewButtonTitle: nil)
        mapTemplate.showTripPreviews(previews, selectedTrip: selected, textConfiguration: configuration)
        for (trip, preview) in zip(trips, previews) {
            mapTemplate.updateEstimates(estimates(trip.distance, trip.seconds), for: preview)
        }
        updateButtons()
        if let trip = selected?.userInfo as? Int {
            context?.emit("preview", payload: ["trip": trip], options: [])
        }
    }

    private func hidePreviews() {
        mapTemplate?.hideTripPreviews()
        previews = []
        updateButtons()
        context?.emit("preview", payload: [:], options: [])
    }

    private func endByDriver() {
        session?.cancelTrip()
        clearGuidance()
        context?.emit("guidanceEnded", payload: [:], options: [])
    }

    private func makeTrip(_ trip: Trip) -> CPTrip {
        let coordinate = CLLocationCoordinate2D(latitude: trip.latitude, longitude: trip.longitude)
        let destination = MKMapItem(placemark: MKPlacemark(coordinate: coordinate))
        destination.name = trip.name
        let choice = CPRouteChoice(summaryVariants: [trip.summary], additionalInformationVariants: [trip.details], selectionSummaryVariants: [trip.summary])
        let route = CPTrip(origin: MKMapItem.forCurrentLocation(), destination: destination, routeChoices: [choice])
        route.userInfo = trip.id
        return route
    }

    private func makeManeuver(_ value: Maneuver) -> CPManeuver {
        let maneuver = CPManeuver()
        maneuver.instructionVariants = [value.instruction, value.shortInstruction]
        maneuver.symbolImage = symbol(value.kind)
        maneuver.junctionImage = junction(value.kind)
        maneuver.initialTravelEstimates = estimates(value.distance, value.seconds)
        if #available(iOS 17.4, *) {
            maneuver.maneuverType = maneuverType(value.kind)
            maneuver.roadFollowingManeuverVariants = [value.road]
        }
        return maneuver
    }

    @available(iOS 18.0, *)
    private func addLanes(_ values: [Maneuver], to session: CPNavigationSession) {
        var added: [CPLaneGuidance] = []
        for (index, value) in values.enumerated() {
            guard let lanes = value.lanes, let instruction = value.laneInstruction else {
                continue
            }

            let guidance = CPLaneGuidance()
            guidance.instructionVariants = [instruction]
            guidance.lanes = lanes.map(makeLane)
            maneuvers[index].linkedLaneGuidance = guidance
            laneGuidances[index] = guidance
            added.append(guidance)
        }
        session.add(added)
    }

    @available(iOS 18.0, *)
    private func makeLane(_ lane: Lane) -> CPLane {
        let angles = lane.angles.map { Measurement(value: $0, unit: UnitAngle.degrees) }
        guard let highlighted = lane.highlighted else {
            return CPLane(angles: angles)
        }

        return CPLane(angles: angles, highlightedAngle: Measurement(value: highlighted, unit: UnitAngle.degrees), isPreferred: lane.preferred ?? false)
    }

    @available(iOS 17.4, *)
    private func maneuverType(_ kind: String) -> CPManeuverType {
        switch kind {
        case "left":
            return .leftTurn
        case "right":
            return .rightTurn
        default:
            return .arriveAtDestination
        }
    }

    private func estimates(_ distance: Double, _ seconds: Double) -> CPTravelEstimates {
        CPTravelEstimates(distanceRemaining: displayed(distance), timeRemaining: seconds)
    }

    // Shows a distance in the units and the steps that the person reads on the road, kilometers or miles to a tenth and meters or feet below one of them to a round step, since CarPlay shows a measurement as it carries it.
    private func displayed(_ meters: Double) -> Measurement<UnitLength> {
        let distance = Measurement(value: meters, unit: UnitLength.meters)
        let imperial = Locale.current.measurementSystem != .metric
        let long = distance.converted(to: imperial ? .miles : .kilometers)
        guard long.value < 1 else {
            return Measurement(value: (long.value * 10).rounded() / 10, unit: long.unit)
        }

        let short = distance.converted(to: imperial ? .feet : .meters)
        let step = imperial ? 50.0 : 10.0
        return Measurement(value: (short.value / step).rounded() * step, unit: short.unit)
    }

    private func symbol(_ kind: String) -> UIImage? {
        let name = switch kind {
        case "left": "arrow.turn.up.left"
        case "right": "arrow.turn.up.right"
        default: "flag.checkered"
        }
        let configuration = UIImage.SymbolConfiguration(pointSize: 44, weight: .semibold)
        return UIImage(systemName: name, withConfiguration: configuration)?.withTintColor(.white, renderingMode: .alwaysOriginal)
    }

    // Draws the crossing of the maneuver from above, the road of the car from the bottom to the middle and the road it turns onto across, with the way of the car in white.
    private func junction(_ kind: String) -> UIImage? {
        guard kind == "left" || kind == "right" else {
            return nil
        }

        let size = Self.junctionSize
        let middle = CGPoint(x: size.width / 2, y: size.height / 2)
        let exit = CGPoint(x: kind == "left" ? 0 : size.width, y: middle.y)
        let renderer = UIGraphicsImageRenderer(size: size)
        return renderer.image { context in
            let graphics = context.cgContext
            graphics.setLineCap(.round)
            graphics.setLineJoin(.round)

            graphics.setStrokeColor(Self.roadColor.cgColor)
            graphics.setLineWidth(18)
            graphics.move(to: CGPoint(x: middle.x, y: size.height))
            graphics.addLine(to: CGPoint(x: middle.x, y: 0))
            graphics.move(to: CGPoint(x: 0, y: middle.y))
            graphics.addLine(to: CGPoint(x: size.width, y: middle.y))
            graphics.strokePath()

            graphics.setStrokeColor(UIColor.white.cgColor)
            graphics.setLineWidth(8)
            graphics.move(to: CGPoint(x: middle.x, y: size.height))
            graphics.addLine(to: middle)
            graphics.addLine(to: exit)
            graphics.strokePath()
        }
    }
}
