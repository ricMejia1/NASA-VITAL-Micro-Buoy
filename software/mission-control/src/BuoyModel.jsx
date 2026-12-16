import { useEffect, useRef, useState } from 'react';
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

// Geometry comes from the supplied STEP assembly; colors are visualization choices.
export default function BuoyModel({ roll, pitch, heading, view = 'isometric' }) {
  const host = useRef(null);
  const attitude = useRef({ roll, pitch, heading });
  const [error, setError] = useState(false);
  attitude.current = { roll, pitch, heading };
  useEffect(() => {
    const element = host.current;
    let renderer;
    try { renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true }); }
    catch { setError(true); return undefined; }
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    renderer.outputColorSpace = THREE.SRGBColorSpace;
    element.appendChild(renderer.domElement);
    const scene = new THREE.Scene();
    const camera = new THREE.PerspectiveCamera(35, 1, .01, 100);
    if (view === 'front') camera.position.set(0, 0, 5.0);
    else { camera.position.set(3.0, 2.2, 4.0); camera.zoom = 1.1; camera.updateProjectionMatrix(); }
    const controls = new OrbitControls(camera, renderer.domElement);
    controls.enableDamping = true; controls.enablePan = false;
    controls.minDistance = 2.3; controls.maxDistance = 10;
    scene.add(new THREE.HemisphereLight(0xffffff, 0x547a84, 2));
    const light = new THREE.DirectionalLight(0xffffff, 2.5);
    light.position.set(3, 6, 4); scene.add(light);
    const orientation = new THREE.Group(); scene.add(orientation);
    let disposed = false;
    fetch('/buoy-assembly.json').then((r) => { if (!r.ok) throw new Error('CAD asset unavailable'); return r.json(); }).then((cad) => {
      if (disposed) return;
      const raw = new THREE.Group();
      cad.meshes.forEach((part, index) => {
        const geometry = new THREE.BufferGeometry();
        geometry.setAttribute('position', new THREE.Float32BufferAttribute(part.attributes.position.array, 3));
        if (part.attributes.normal?.array) geometry.setAttribute('normal', new THREE.Float32BufferAttribute(part.attributes.normal.array, 3));
        else geometry.computeVertexNormals();
        geometry.setIndex(part.index.array);
        const material = new THREE.MeshStandardMaterial({ color: index === 0 ? 0xd2d7d4 : 0x500000, roughness: .6, metalness: .12 });
        raw.add(new THREE.Mesh(geometry, material));
      });
      const box = new THREE.Box3().setFromObject(raw); const center = box.getCenter(new THREE.Vector3());
      const size = box.getSize(new THREE.Vector3());
      raw.position.sub(center); raw.scale.setScalar(2.3 / Math.max(size.x, size.y, size.z));
      // The supplied assembly's top is along STEP -Z; orient it upward in the viewer.
      raw.position.copy(center).multiplyScalar(-raw.scale.x);
      const zUp = new THREE.Group(); zUp.rotation.x = Math.PI / 2; zUp.add(raw); orientation.add(zUp);
    }).catch(() => { if (!disposed) setError(true); });
    const resize = () => { const w = element.clientWidth || 1, h = element.clientHeight || 1; renderer.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix(); };
    const observer = new ResizeObserver(resize); observer.observe(element); resize();
    const clock = new THREE.Clock();
    renderer.setAnimationLoop(() => {
      const a = attitude.current;
      const dt = Math.min(clock.getDelta(), .1);
      orientation.rotation.order = 'YXZ';
      orientation.rotation.x = THREE.MathUtils.damp(orientation.rotation.x, THREE.MathUtils.degToRad(a.pitch ?? 0), 2, dt);
      const targetHeading = THREE.MathUtils.degToRad(a.heading ?? 0);
      const headingDelta = Math.atan2(Math.sin(targetHeading - orientation.rotation.y), Math.cos(targetHeading - orientation.rotation.y));
      orientation.rotation.y += headingDelta * (1 - Math.exp(-2 * dt));
      orientation.rotation.z = THREE.MathUtils.damp(orientation.rotation.z, THREE.MathUtils.degToRad(-(a.roll ?? 0)), 2, dt);
      controls.update(); renderer.render(scene, camera);
    });
    return () => { disposed = true; observer.disconnect(); renderer.setAnimationLoop(null); controls.dispose(); scene.traverse((o) => { o.geometry?.dispose(); o.material?.dispose(); }); renderer.dispose(); renderer.domElement.remove(); };
  }, [view]);
  return <div className="cad-viewer" ref={host} role="img" aria-label={`Interactive ${view} view of the buoy CAD assembly`}>{error && <span className="cad-error">3D model unavailable in this browser</span>}</div>;
}
