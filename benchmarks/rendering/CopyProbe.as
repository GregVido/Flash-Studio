package {
import flash.display.*;
import flash.geom.*;
[SWF(width="950", height="560", frameRate="25")]
public class CopyProbe extends Sprite {
public function CopyProbe(){
 var group:Sprite=new Sprite();
 stage.color=0x343448;
 for(var row:int=0;row<5;row++){
  for(var col:int=0;col<5;col++){
   var layer:Sprite=new Sprite();group.addChild(layer);layer.x=8+col*190;layer.y=7+row*112;
   var g:Graphics=layer.graphics;
   var m:Matrix=new Matrix();
   var pad:int=row==1||row==2?38:0;
   m.createGradientBox(174-2*pad,96-pad,col==1?0.75:0,pad,pad/2);
   var alpha:Array=row==3?[0.2,0.65,0]:[1,1,1];
   var spread:String=row==1?"reflect":row==2?"repeat":"pad";
   g.beginGradientFill(col>=2?"radial":"linear",[0xF32C59,0x24EFBC,0x08203A],alpha,[0,100,255],m,spread,row==4?"linearRGB":"rgb",col==3?0.65:col==4?-0.85:0);
   g.drawRect(0,0,174,96);g.endFill();
  }
 }
 var pixels:BitmapData=new BitmapData(950,560,true,0);
 pixels.draw(group);
 addChild(new Bitmap(pixels));
}
}
}