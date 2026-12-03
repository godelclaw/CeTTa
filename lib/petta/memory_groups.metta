; Atomically replace one caller-named group of Memory rows in a durable space.
; A group head holds its revision, caller metadata and the IDs it owns. The rows
; keep their usual representation and can be queried with other collection rows.
!(import! &self (library lib_memory_collection))
!(import! &self (library space_transaction))
!(import! &self (library store))
!(import! &self (library json))

(= (memory:group-header $group $heads)
   (case $heads
     ((() (GroupVersion 0 Missing ()))
      (((MemoryGroupV1 $group $generation $metadata $ids)) (GroupVersion $generation $metadata $ids))
      ($other (SpaceRefused invalid-group-head)))))

; Read before capturing the source bytes. Preparing chunks needs no open lease.
(= (memory:group-read $socket $handle $group)
   (if (not (is-ground $group)) (SpaceRefused nonground-group)
     (let $pattern (MemoryGroupV1 $group $generation $meta $ids)
     (case (space:observe $socket $handle ((scope head $pattern $pattern)) () 2 30000)
       (((SpaceObserved (space $uuid $sid $_ $_ $_ $_ $_) $_ $_ ((SpaceRead head $heads)))
         (case (memory:group-header $group $heads)
           (((GroupVersion $gen $metadata $members) (GroupBase $uuid $sid $group $gen $metadata $members))
            ($bad $bad))))
        ($failure $failure))))))

(= (memory:row-scope $id)
   (let $pattern (Memory $id $r $p $v $doc $meta) (scope $id $pattern $pattern)))

; The operation key is durable. Hash the complete command wire value (including
; raw tensor bytes), so changing the input under the same key is a conflict.
(= (memory:group-replace $socket $handle $base $key $profile $dimensions $domain $metadata $rows)
   (case ($handle $base)
     ((((space $uuid $sid $_ $_ $_ $_ $_) (GroupBase $uuid $sid $group $generation $prior $owned))
       (if (not (and (and (is-ground ($base $profile $dimensions $domain $metadata $rows)) (== (get-type $key) String))
                     (and (== (get-metatype $rows) Expression) (or (== $domain finite) (== $domain cosine)))))
         (SpaceRefused invalid-group-command)
         (case (store:encode ($base $profile $dimensions $domain $metadata $rows))
         (((StoreEncoded $bytes)
           (memory:group-prepare $socket $handle $base $key (str:sha256 $bytes)
             $profile $dimensions $domain $metadata $rows))
          ($failure $failure)))))
      ($other (SpaceRefused group-store-mismatch)))))

(= (memory:group-prepare $socket $handle (GroupBase $u $s $group $generation $prior $owned)
       $key $digest $profile $dimensions $domain $metadata $rows)
   (let* (($checks (map-atom $rows $row (memory:validate-vector $profile $dimensions $domain $row)))
          ($bad (filter-atom $checks $result (!= $result Valid)))
          ($ids (map-atom $rows $row (let (Memory $id $_ $_ $_ $_ $_) $row $id))))
     (if (!= $bad ()) (car-atom $bad)
       (if (!= (size-atom (unique-atom $ids)) (size-atom $rows)) (SpaceRefused invalid-group-ids)
         (let* (($header (MemoryGroupV1 $group $g $m $i))
                ($contract (MemoryProfile $p $description))
                ($points (map-atom (unique-atom (union-atom $owned $ids)) $id (memory:row-scope $id)))
                ($reads (list:append ((scope header $header $header) (scope profile $contract $contract)) $points))
                ($writes (cons-atom $header (map-atom $points $scope (let (scope $_ $pat $_) $scope $pat))))
                ($started (space:begin $socket $handle $key $digest $reads $writes 2 30000)))
           (case $started
             (((SpaceTransaction (SpaceObserved $_ $_ $_ $results) $_ $_)
               (memory:group-commit $socket $started $group (GroupVersion $generation $prior $owned)
                 $profile $dimensions $metadata $rows $ids (cdr-atom $results)))
              ($replay-or-error $replay-or-error))))))))

(= (memory:group-old-ops $owned $points)
   (if (== $points ()) ()
     (let* (((SpaceRead $id $old) (car-atom $points)) ($rest (cdr-atom $points)))
       (case $old
         ((() (memory:group-old-ops $owned $rest))
          (($one)
           (if (memory:member $id $owned)
             (case (memory:group-old-ops $owned $rest)
               (((SpaceRefused $why) (SpaceRefused $why)) ($ops (cons-atom (remove $one) $ops))))
             (SpaceRefused (occupied-id $id))))
          ($duplicates (SpaceRefused (duplicate-id $id))))))))

(= (memory:group-commit $socket $tx $group (GroupVersion $gen $before $owned)
       $profile $dim $metadata $rows $ids $results)
   (let* (((SpaceRead header $heads) (car-atom $results))
          (($contract $points) (decons-atom (cdr-atom $results))))
     (if (!= (memory:group-header $group $heads) (GroupVersion $gen $before $owned))
       (SpaceRefused stale-group-version)
       (case $contract
         (((SpaceRead profile ((MemoryProfile $profile $desc)))
           (if (== $dim (memory:profile-dimension $desc))
             (case (memory:group-old-ops $owned $points)
               (((SpaceRefused $why) (SpaceRefused $why))
                ($removed
                 (let* (($next (+ $gen 1))
                        ($head (MemoryGroupV1 $group $next $metadata $ids))
                        ($drop (map-atom $heads $old (remove $old)))
                        ($put (map-atom $rows $row (add $row)))
                        ($ops (list:append $drop (list:append $removed (cons-atom (add $head) $put)))))
                   (space:publish $socket $tx (space:request-id) (GroupVersion $next $metadata $ids) $ops)))))
             (SpaceRefused group-dimension-mismatch)))
          ($other (SpaceRefused group-profile-mismatch)))))))

(= (memory:one-result $stage $results)
   (case $results ((($one) $one) ($other (SpaceRefused (callback-cardinality $stage (size-atom $other)))))))

; Read exactly once after observing the group. The caller supplies both the
; content identity (which can include preparation configuration) and the
; preparation function. A refused preparation publishes nothing.
(= (memory:group-refresh $socket $handle $group $key $profile $dim $domain $read $identity $prepare)
   (case (memory:group-read $socket $handle $group)
     (((GroupBase $u $s $group $gen $old $ids)
       (let $base (GroupBase $u $s $group $gen $old $ids)
         (case (memory:one-result read (collapse (eval ($read $group))))
           (((GroupInput $bytes)
             (case (memory:one-result identity (collapse (eval ($identity $bytes))))
               (((SpaceRefused $why) (SpaceRefused $why))
                ((Error $origin $detail) (Error $origin $detail))
                ($stamp (case $old
                 (((GroupMetadata $stamp $_) (GroupUnchanged $gen))
                  ($different
                   (case (memory:one-result prepare (collapse (eval ($prepare $group $bytes))))
                     (((GroupPrepared $meta $rows)
                       (memory:group-replace $socket $handle $base $key $profile $dim $domain
                         (GroupMetadata $stamp $meta) $rows))
                      ($failure $failure))))))))))
            ($failure $failure)))))
      ($failure $failure))))

(= (memory:profile-dimension $description)
   (let $dim (json:get (json:parse $description) "embedding_output_dim")
     (if (if (memory:integer? $dim) (> $dim 0) False) $dim
       (SpaceRefused invalid-profile-dimensions))))

; Install the embedding description once on an empty space. The native caller
; supplies its profile identity and serialized description, just as on reopen.
(= (memory:ensure-profile $socket $handle $profile $description)
   (let* (($pat (MemoryProfile $p $d))
          ($dim (memory:profile-dimension $description)))
     (if (== $dim (SpaceRefused invalid-profile-dimensions)) $dim
       (case (space:observe $socket $handle ((scope profile $pat $pat)) ($pat) 2 30000)
         (((SpaceObserved $h $rs $ws ((SpaceRead profile $found)))
           (case $found
             ((() (let (space $_ $_ $_ $_ $_ $_ $count) $h
                    (if (== $count 0)
                      (case (space:commit $socket (SpaceObserved $h $rs $ws ((SpaceRead profile ())))
                              (space:request-id) ((add (MemoryProfile $profile $description))))
                        (((reply $_ ok $_) (MemoryProfile $profile $description)) ($failure $failure)))
                      (SpaceRefused nonempty-unprofiled-collection))))
              (((MemoryProfile $profile $description)) (MemoryProfile $profile $description))
              ($other (SpaceRefused profile-mismatch)))))
          ($failure $failure))))))

; Both scopes must come from the same revision. The selector receives a local
; immutable snapshot; unrelated personal records and grouped records coexist.
(= (memory:recall-space $socket $handle $query $k $filter $selector $limit $lease)
   (if (not (memory:valid-filter? $filter)) (MemoryFailure query invalid-filter)
   (let* (($row (Memory $id $r $p $v $doc $meta)) ($header (MemoryProfile $profile $desc))
          ($observation (space:observe $socket $handle
            ((scope profile $header $header) (scope rows $row $row)) () $limit $lease)))
     (case $observation
       (((SpaceObserved $_ $_ $_ ((SpaceRead profile ((MemoryProfile $identity $description))) (SpaceRead rows $all)))
         (case (memory:profile-dimension $description)
           (((SpaceRefused $why) (SpaceRefused $why))
            ($dim (let* (($eligible (filter-atom $all $entry
                  (let (Memory $_ $_ $_ $_ $_ $m) $entry (memory:filter $m $filter))))
                ($failures (collapse (memory:load-error $identity $dim finite (superpose $eligible)))))
           (if (== $failures ()) (memory:run-selector $dim $query $k $selector $eligible)
             (car-atom $failures)))))))
        ((SpaceObserved $_ $_ $_ $_) (SpaceRefused invalid-collection-profile))
        ($failure $failure))))))
