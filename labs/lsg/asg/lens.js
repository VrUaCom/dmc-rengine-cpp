// The camera. Without a perspective all that is far looks as large as what is near, and the eye, which expects less, takes it for larger.
import {Matrix4,OrthographicCamera,Vector3} from 'three'
const NEAR=1,DEEP=7000                                                // mm of depth that the picture without a perspective holds
/** For controls it stays a camera without perspective: the frame at the target is the same, and so are zoom and shift. The picture itself is
 *  that of an eye `far` mm away from the target; Infinity draws it as a plan. */
export class Lens extends OrthographicCamera{
 constructor(){super(-1,1,1,-1,NEAR,DEEP);this.far_=Infinity}
 /** Where the eye stands before its target: this far away, or anywhere outside the body for a plan. */
 get stand(){return Number.isFinite(this.far_)?this.far_:2600}
 updateProjectionMatrix(){
  super.updateProjectionMatrix();const D=this.far_;if(!(D<Infinity))return
  // Depth is cut so that a mm at the target counts as much as in the plan: what is drawn a little nearer than it lies stays right.
  const back=D+1600,front=back*D*D/(DEEP*back+D*D),k=front/D/this.zoom,x=(this.right+this.left)/2,y=(this.top+this.bottom)/2,w=(this.right-this.left)/2,h=(this.top-this.bottom)/2
  this.projectionMatrix.makePerspective((x-w)*k,(x+w)*k,(y+h)*k,(y-h)*k,front,back,this.coordinateSystem);this.projectionMatrixInverse.copy(this.projectionMatrix).invert()
 }
 /** The line of sight through a point of the picture, -1..1. */
 sight({x,y},ray){
  const at=z=>new Vector3(x,y,z).applyMatrix4(this.projectionMatrixInverse).applyMatrix4(this.matrixWorld),a=at(-1),b=at(1)
  ray.set(a,b.sub(a).normalize());return ray
 }
}
